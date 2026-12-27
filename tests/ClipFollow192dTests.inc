// Round 192d (issue #493, PR #585): three more edits of sounding audio clips (core/ClipFollow.h), found by reading the repair.

#include "core/ClipFollow.h"

namespace clipfollow192d
{
using namespace lynx;

constexpr double rate = 44100.0;
constexpr int block = 512;

// channel 0: a 20 s sweep (its pitch tells where the file is read); one long clip of it, and a clip of channel 1 far later
struct Rig
{
    Song song;
    std::shared_ptr<SampleData> data;
    RackState::Factories factories;
    double tps = 0.0;

    explicit Rig (std::int64_t start)
    {
        data = std::make_shared<SampleData>();
        const int total = (int) rate * 20;
        data->sampleRate = rate;
        data->left.resize ((std::size_t) total);
        double phase = 0.0;
        for (int i = 0; i < total; ++i)
        {
            phase += 2.0 * 3.141592653589793 * (150.0 + 40.0 * i / rate) / rate;
            data->left[(std::size_t) i] = 0.25f * (float) std::sin (phase);
        }
        data->right = data->left;
        factories.samples = [d = data] (const std::string&) { return std::shared_ptr<const SampleData> (d); };
        song.bpm = 120.0;
        song.mixer = Song::defaultMixer (2);
        song.playlistTracks.resize (4);
        song.mode = PlayMode::song;
        for (int c = 0; c < 2; ++c)
        {
            ChannelDef ch;
            ch.instrument = InstrumentKind::audioClip;
            ch.samplePath = "/clipfollow192d/sweep.wav";
            ch.mixerTrack = 1;
            song.channels.push_back (ch);
            Clip k;
            k.kind = ClipKind::audio;
            k.channel = c;
            k.track = c;
            k.uid = 2001 + (std::uint64_t) c;
            k.start = c == 0 ? start : 200 * ppq;
            k.length = 32 * ppq;
            song.playlist.push_back (k);
        }
        tps = ticksPerSample (song.bpm, rate);
    }
};

// Each snapshot is built from what AudioEngine::publishSong hands on of the one before (AudioEngine.cpp, lastPublishedShape),
// not from that whole snapshot: with the whole one #493's tests were green while the program was not repaired.
struct Publisher
{
    explicit Publisher (const RackState::Factories& f) : factories (f) {}
    const RackState::Factories& factories;
    RackState shape;
    std::vector<std::unique_ptr<const RackState>> all; // (the renderer may still play an earlier one)

    const RackState* publish (const Song& song)
    {
        all.push_back (RackState::build (song, all.empty() ? nullptr : &shape, rate, factories));
        const auto& s = *all.back();
        shape.song.channels = song.channels;
        shape.song.mixer = song.mixer;
        shape.song.playlist = song.playlist;
        shape.song.bpm = song.bpm;
        shape.clipStep = s.clipStep;
        shape.instruments = s.instruments;
        shape.effects = s.effects;
        shape.serial = s.serial;
        shape.sampleRate = s.sampleRate;
        shape.staleStretch = s.staleStretch;
        shape.staleSpeed = s.staleSpeed;
        shape.playedStretchSeconds = s.playedStretchSeconds;
        shape.latencies = s.latencies;
        shape.pdc = s.pdc;
        shape.bypassWhenIdle = s.bypassWhenIdle;
        shape.channelDelays = s.channelDelays;
        shape.sendDelays = s.sendDelays;
        shape.sideLines = s.sideLines;
        shape.hwRoutes = s.hwRoutes;
        shape.shifterStock = s.shifterStock;
        return &s;
    }
};

inline float peak (const std::vector<float>& x, std::size_t from)
{
    auto p = 0.0f;
    for (auto i = from; i < x.size(); ++i)
        p = std::max (p, std::abs (x[i]));
    return p;
}
} // namespace clipfollow192d

// An edit and the sort after it (PlaylistComponent::sortClips) publish twice; the renderer often plays only the second one.
// The first deletes the sounding clip: it must be silent after that, however many snapshots came before (the chain of steps
// is limited to clipfollow::Step::maxDepth: two rounds of it here).
TEST (clipfollow192d_two_edits_between_two_blocks_are_never_lost)
{
    using namespace clipfollow192d;
    int lost = 0, unheard = 0;
    std::string which;
    for (int before = 0; before < 2 * clipfollow::Step::maxDepth + 1; ++before)
    {
        Rig rig (0);
        auto song = rig.song;
        Publisher publisher (rig.factories);
        const auto* current = publisher.publish (song);
        RackRenderer renderer;
        renderer.prepare (rate, 2048);
        std::vector<float> l (block), r (block), out;
        int k = 0;
        const auto play = [&] (int blocks) {
            out.clear();
            for (int i = 0; i < blocks; ++i, ++k)
            {
                renderer.process (current, true, k * block * rig.tps, block, l.data(), r.data());
                out.insert (out.end(), l.begin(), l.end());
            }
        };
        play (20);
        for (int i = 0; i < before; ++i) // (each one played: the clip far later gets another length)
        {
            song.playlist.edit()[1].length += ppq;
            current = publisher.publish (song);
            play (1);
        }
        play (4);
        unheard += peak (out, 0) > 0.05f ? 0 : 1;
        song.playlist.edit().erase (song.playlist.edit().begin());
        publisher.publish (song); // (never played)
        std::stable_sort (song.playlist.edit().begin(), song.playlist.edit().end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
        current = publisher.publish (song);
        play (40);
        if (peak (out, 20 * block) > 0.001f)
        {
            ++lost;
            which += (which.empty() ? "" : ", ") + std::to_string (before);
        }
    }
    if (lost > 0)
        std::printf ("  the deleted clip played on after %s earlier snapshots\n", which.c_str());
    CHECK (unheard == 0);
    CHECK (lost == 0);
}

// A drag that ends exactly where it began, with a new voice started on the way (dragged past the play head and back under it,
// the song looping, or the song position set meanwhile): that voice reads from where the clip was then, not from its place.
TEST (clipfollow192d_a_clip_dragged_away_and_back_plays_from_its_place)
{
    using namespace clipfollow192d;
    struct Case
    {
        const char* name;
        std::int64_t start, songEnd;
        std::vector<std::pair<int, std::int64_t>> moves; // (block, how far from its start the clip is then)
        int release, blocks, seekAt;
    };
    // (a beat = 43 blocks; the clip under test lasts 8 beats in the looping song, 32 in the others)
    for (const auto& c : { Case { "straight back", 4 * ppq, 0, { { 260, ppq }, { 262, 0 } }, 264, 420, -1 }, // (its voice never ended)
                           Case { "past the play head and back", 4 * ppq, 0, { { 260, 8 * ppq }, { 262, ppq }, { 264, 0 } }, 266, 420, -1 },
                           Case { "the song position set meanwhile", 4 * ppq, 0, { { 260, ppq }, { 268, 0 } }, 270, 420, 264 },
                           Case { "the song looping meanwhile", 0, 12 * ppq, { { 130, ppq }, { 650, 0 } }, 652, 800, -1 } })
    {
        Rig rig (c.start);
        auto song = rig.song;
        if (c.songEnd > 0)
        {
            song.playlist.edit()[0].length = 8 * ppq;
            song.playlist.edit()[1].length = ppq;
            song.playlist.edit()[1].start = c.songEnd - ppq;
        }
        std::vector<double> at;
        for (int k = 0, p = 0; k < c.blocks; ++k, ++p)
        {
            if (k == c.seekAt)
                p += 40; // (~0.46 s on, still in the clip)
            at.push_back (p * block * rig.tps);
        }
        Publisher publisher (rig.factories);
        const auto* current = publisher.publish (song);
        if (c.songEnd > 0)
            CHECK (current->schedule.songLength == c.songEnd);
        RackRenderer dragged, fresh;
        dragged.prepare (rate, 2048);
        fresh.prepare (rate, 2048);
        std::vector<float> l (block), r (block), out, want;
        for (int k = 0; k < c.blocks; ++k)
        {
            for (const auto& [when, moved] : c.moves)
                if (k == when)
                {
                    rig.factories.keepMovedClips = true;
                    song.playlist.edit()[0].start = c.start + moved;
                    current = publisher.publish (song);
                }
            if (k == c.release) // (nothing changes in it: the button is up)
            {
                rig.factories.keepMovedClips = false;
                current = publisher.publish (song);
            }
            dragged.process (current, true, at[(std::size_t) k], block, l.data(), r.data());
            out.insert (out.end(), l.begin(), l.end());
        }
        const auto alone = RackState::build (song, nullptr, rate, rig.factories);
        for (int k = 0; k < c.blocks; ++k)
        {
            fresh.process (alone.get(), true, at[(std::size_t) k], block, l.data(), r.data());
            want.insert (want.end(), l.begin(), l.end());
        }
        const auto from = (std::size_t) (c.release + 22) * block; // (0.25 s after the release)
        auto worst = 0.0f;
        for (auto i = from; i < out.size(); ++i)
            worst = std::max (worst, std::abs (out[i] - want[i]));
        if (worst > 0.01f)
            std::printf ("  %s: up to %.3f away from the clip played from its place\n", c.name, worst);
        CHECK (peak (want, from) > 0.05f);
        CHECK (worst <= 0.01f);
    }
}

// Render-ahead dropped its blocks: silenceChannels ends the channels' voices and their clips go on at the next block, also
// when that block brings a new snapshot whose audio clips did not change.
TEST (clipfollow192d_silenced_channels_go_on_with_a_new_snapshot)
{
    using namespace clipfollow192d;
    for (const auto edited : { false, true })
    {
        Rig rig (0);
        auto song = rig.song;
        Publisher publisher (rig.factories);
        const auto* current = publisher.publish (song);
        RackRenderer renderer;
        renderer.prepare (rate, 2048);
        std::vector<float> l (block), r (block), out;
        for (int k = 0; k < 120; ++k)
        {
            if (k == 60)
            {
                std::vector<char> channels ((std::size_t) RackRenderer::maxChannels, 0);
                channels[0] = 1;
                renderer.silenceChannels (*current, channels.data());
                if (edited)
                {
                    song.channels.edit()[1].volume = 0.5f;
                    current = publisher.publish (song);
                }
            }
            renderer.process (current, true, k * block * rig.tps, block, l.data(), r.data());
            out.insert (out.end(), l.begin(), l.end());
        }
        const auto after = peak (out, 80 * block);
        if (after <= 0.05f)
            std::printf ("  %s: silent after its voices were ended (peak %.4f)\n", edited ? "with a new snapshot" : "with the same snapshot", after);
        CHECK (after > 0.05f);
    }
}
