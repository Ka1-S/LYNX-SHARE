// Round 190wm (0.1.35's second batch of bug fixes and small items): #468 the output guard and the chain-preset audit, #456
// Make unique cloning the pattern's channels, #476 the I/O column's click, #473 / #341 the empty Simple song's one hint,
// the LYNX extras' defaults. The UI parts (#469, #470, #466, #471, #462, #467, #454, #429) are --round190wmtest.

#include "core/ChainPresets.h"
#include "core/EditorPolish.h"
#include "core/Effects.h"
#include "core/ExtrasDefaults.h"
#include "core/LynxExtras.h"
#include "core/OutputGuard.h"
#include "core/RackOps.h"
#include "core/SimpleTracks.h"
#include "core/TrackHeaderLayout.h"

#include <iostream>
#include <map>
#include <random>

namespace bugs190wm
{
// a drum-like test signal: a decaying noise burst every quarter second over a quiet sine, peaks near 0.9
inline void drums (std::vector<float>& l, std::vector<float>& r, std::int64_t& at, double rate, std::mt19937& random)
{
    for (std::size_t i = 0; i < l.size(); ++i, ++at)
    {
        const auto inBeat = (double) (at % (std::int64_t) (rate * 0.25)) / rate;
        const auto env = (float) std::exp (-inBeat * 30.0);
        const auto tone = 0.1f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * (double) at / rate);
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        l[i] = 0.8f * env * noise (random) + tone;
        r[i] = 0.8f * env * noise (random) + tone;
    }
}
} // namespace bugs190wm

TEST (bugs190wm_468_output_guard_passes_a_normal_mix_bit_exact)
{
    using namespace lynx::outputguard;
    enabled().store (true);
    Guard guard;
    std::vector<float> l (512), r (512);
    for (int block = 0; block < 400; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            // a loud mix: peaks at +12 dBFS (a Master pushed hard), never far over
            l[(std::size_t) i] = 3.9f * std::sin ((float) (block * 512 + i) * 0.01f);
            r[(std::size_t) i] = -l[(std::size_t) i];
        }
        const auto before = l;
        float* ch[] = { l.data(), r.data() };
        CHECK (! guard.process (ch, 2, 512, 48000.0));
        CHECK (l == before);
    }
    CHECK (guard.trips() == 0 && ! guard.isMuted());
}

TEST (bugs190wm_468_output_guard_mutes_nan_inf_and_a_runaway_then_recovers)
{
    using namespace lynx::outputguard;
    enabled().store (true);
    const auto rate = 48000.0;
    std::vector<float> l (480), r (480);
    float* ch[] = { l.data(), r.data() };
    const auto fill = [&] (float v) {
        std::fill (l.begin(), l.end(), v);
        std::fill (r.begin(), r.end(), v);
    };
    const auto silent = [&] { return std::all_of (l.begin(), l.end(), [] (float x) { return x == 0.0f; }); };

    // NaN: muted in the same block
    {
        Guard guard;
        fill (0.1f);
        l[100] = std::numeric_limits<float>::quiet_NaN();
        CHECK (guard.process (ch, 2, 480, rate));
        CHECK (guard.isMuted() && guard.trips() == 1 && silent());
    }
    // inf and a blow-up (+60 dBFS): at once
    for (const auto v : { std::numeric_limits<float>::infinity(), 2000.0f })
    {
        Guard guard;
        fill (0.1f);
        r[5] = v;
        CHECK (guard.process (ch, 2, 480, rate));
        CHECK (silent());
    }
    // a runaway: over +24 dBFS for 0.3 s mutes; 0.2 s of it does not
    {
        Guard guard;
        int blocks = 0;
        for (; blocks < 100 && ! guard.isMuted(); ++blocks)
        {
            fill (20.0f);
            guard.process (ch, 2, 480, rate);
        }
        CHECK (blocks == 30); // (30 blocks of 10 ms)
        CHECK (silent());
        Guard brief;
        for (int b = 0; b < 20; ++b)
        {
            fill (20.0f);
            brief.process (ch, 2, 480, rate);
        }
        fill (0.5f);
        brief.process (ch, 2, 480, rate);
        CHECK (! brief.isMuted() && brief.trips() == 0);

        // recovery: still bad keeps it muted; 0.5 s clean brings it back with a fade from silence
        for (int b = 0; b < 100; ++b)
        {
            fill (20.0f);
            guard.process (ch, 2, 480, rate);
        }
        CHECK (guard.isMuted() && guard.trips() == 1);
        int clean = 0;
        for (; clean < 200 && guard.isMuted(); ++clean)
        {
            fill (0.5f);
            guard.process (ch, 2, 480, rate);
        }
        CHECK (clean == 50); // (0.5 s)
        CHECK (l.front() > 0.0f && l.front() < 0.05f && l.back() > l.front()); // (the fade's start)
        for (int b = 0; b < 10; ++b)
        {
            fill (0.5f);
            guard.process (ch, 2, 480, rate);
        }
        CHECK (l.front() == 0.5f && l.back() == 0.5f); // (whole again)
    }
    // the switch off: nothing is touched, NaN included (core/SoftClip.h still makes it silence)
    {
        enabled().store (false);
        Guard guard;
        fill (20.0f);
        l[3] = std::numeric_limits<float>::quiet_NaN();
        CHECK (! guard.process (ch, 2, 480, rate));
        CHECK (l[0] == 20.0f && std::isnan (l[3]) && guard.trips() == 0);
        enabled().store (true);
    }
}

// #468 audit: the Simple layout's Effects tab replaces an insert's chain with a preset while it plays. The engine keeps a
// running effect when the new chain has the same kind in that slot (core/RackRenderer.cpp), so the effect jumps from one
// preset's values to the other's with its state. Every factory preset's effect, switched to every other preset's values
// of the same kind under a drum loop, must stay valid and bounded (well under the guard's +24 dBFS).
TEST (bugs190wm_468_chain_preset_switches_stay_stable)
{
    using namespace lynx;
    const auto rate = 44100.0;
    std::map<int, std::vector<EffectSlot>> byKind;
    for (const auto& preset : chains::factory())
        for (const auto& slot : chains::slots (preset))
            if (slot.kind != EffectKind::plugin && slot.kind != EffectKind::patcher && slot.kind != EffectKind::parallel
                && slot.kind != EffectKind::edison)
            {
                auto& list = byKind[(int) slot.kind];
                if (std::none_of (list.begin(), list.end(), [&slot] (const EffectSlot& s) { return s.params == slot.params; }))
                    list.push_back (slot);
            }
    CHECK (! byKind.empty());
    int pairs = 0, bad = 0;
    std::mt19937 random (190);
    std::vector<float> l (256), r (256);
    for (const auto& [kind, slots] : byKind)
        for (std::size_t a = 0; a < slots.size(); ++a)
            for (std::size_t b = 0; b < slots.size(); ++b)
            {
                if (a == b && slots.size() > 1)
                    continue;
                auto fx = makeEffect (slots[a]);
                if (fx == nullptr)
                    continue;
                fx->prepare (rate);
                fx->reset();
                ++pairs;
                std::int64_t at = 0;
                float peak = 0.0f;
                bool finite = true;
                for (int block = 0; block < (int) (1.3 * rate / 256); ++block)
                {
                    bugs190wm::drums (l, r, at, rate, random);
                    fx->process (l.data(), r.data(), 256, (double) block * 256 < 0.3 * rate ? slots[a].params : slots[b].params, 120.0);
                    for (int i = 0; i < 256; ++i)
                    {
                        finite = finite && std::isfinite (l[(std::size_t) i]) && std::isfinite (r[(std::size_t) i]);
                        peak = std::max ({ peak, std::abs (l[(std::size_t) i]), std::abs (r[(std::size_t) i]) });
                    }
                }
                if (! finite || peak >= 8.0f)
                {
                    ++bad;
                    std::cerr << "chain preset switch: kind " << kind << " " << a << " -> " << b << (finite ? "" : " NOT FINITE") << " peak " << peak << "\n";
                }
            }
    CHECK (pairs > 20);
    CHECK (bad == 0);
}

TEST (bugs190wm_456_make_unique_clones_the_patterns_channels_only_with_the_extra)
{
    using namespace lynx;
    const auto make = [] {
        Song song;
        song.mixer = Song::defaultMixer (4);
        for (const auto* name : { "Kick", "Hat", "Snare" })
        {
            ChannelDef c;
            c.name = name;
            c.mixerTrack = (int) song.channels.size() + 1;
            c.pan = 0.0f;
            song.channels.push_back (c);
        }
        Pattern p;
        p.name = "Pattern 1";
        for (const auto ch : { 0, 1 }) // (the pattern plays Kick and Hat, not Snare)
        {
            Note n;
            n.channel = ch;
            n.start = ch * ppq;
            n.length = ppq / 4;
            p.notes.push_back (n);
        }
        p.channelLoops.push_back ({ 1, ChannelLoop::nextBeat });
        song.patterns.push_back (p);
        Pattern other; // another pattern on Hat: it keeps the original channel
        Note n;
        n.channel = 1;
        other.notes.push_back (n);
        song.patterns.push_back (other);
        for (int k = 0; k < 2; ++k)
        {
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.start = k * ppq * 16;
            c.length = ppq * 16;
            song.playlist.push_back (c);
        }
        return song;
    };
    // off (FL): the copy plays the same channels
    {
        auto song = make();
        polish::makeClipsUnique (song, { 1 });
        CHECK (song.patterns.size() == 3 && song.channels.size() == 3);
        CHECK (song.playlist[1].pattern == 2 && song.playlist[0].pattern == 0);
        CHECK (song.patterns[2].notes[0].channel == 0 && song.patterns[2].notes[1].channel == 1);
    }
    // on: Kick and Hat are cloned right below themselves; the copy plays the clones, the rest is untouched
    {
        auto song = make();
        polish::makeClipsUnique (song, { 1 }, true);
        CHECK (song.channels.size() == 5);
        // rows: Kick, Kick #2, Hat, Hat #2, Snare
        CHECK (song.channels[0].name == "Kick" && song.channels[1].name == "Kick #2" && song.channels[2].name == "Hat"
               && song.channels[3].name == "Hat #2" && song.channels[4].name == "Snare");
        const auto& copy = song.patterns[2].notes;
        CHECK (copy.size() == 2 && copy[0].channel == 1 && copy[1].channel == 3);
        const auto& source = song.patterns[0].notes;
        CHECK (source[0].channel == 0 && source[1].channel == 2); // (the source follows its channels to their new rows)
        CHECK (song.patterns[1].notes[0].channel == 2);            // (another pattern on Hat: still Hat)
        CHECK (song.patterns[2].channelLoops.size() == 1 && song.patterns[2].channelLoops[0].channel == 3);
        CHECK (song.patterns[0].channelLoops[0].channel == 2);
        // its own pan now
        song.channels[3].pan = 0.7f;
        CHECK (song.channels[2].pan == 0.0f);
        CHECK (song.channels[1].mixerTrack == song.channels[0].mixerTrack); // (the clone keeps the mixer track)
    }
    CHECK (! patternclone::uniqueClonesChannels()); // (off by default: FL's rule)
}

TEST (bugs190wm_476_io_column_click_selects_unless_the_extra_or_ctrl)
{
    using namespace lynx::trackheader;
    CHECK (! ioOneClick());
    CHECK (! ioOpensRouting (false));
    CHECK (ioOpensRouting (true));
    ioOneClick() = true;
    CHECK (ioOpensRouting (false));
    ioOneClick() = false;
}

TEST (bugs190wm_extras_listed_with_their_defaults)
{
    using namespace lynx;
    for (const auto* id : { "patterns.uniqueClonesChannels", "playlist.ioOneClick", "simple.fxCount", "audio.outputGuard" })
        CHECK (std::any_of (std::begin (extras::items), std::end (extras::items), [id] (const extras::Item& i) { return i.id == id; }));
    CHECK (extras::defaultOn ("audio.outputGuard") && ! extras::flExactOn ("audio.outputGuard") && outputguard::enabled().load());
    CHECK (! extras::defaultOn ("patterns.uniqueClonesChannels") && ! patternclone::uniqueClonesChannels());
    CHECK (! extras::defaultOn ("playlist.ioOneClick") && ! trackheader::ioOneClick());
    CHECK (! extras::defaultOn ("simple.fxCount") && ! simpletracks::fxShowsCount);
}
