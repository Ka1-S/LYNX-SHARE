// Round 192e (issue #493): the audio device came back (or was opened again) while the song plays: the renderer is
// prepared again, which ends every voice. On 0.1.35.1 an audio clip in progress stayed silent after that until the next
// Stop / Play, jump or edit (a Windows Audio endpoint hidden for 3 s and shown again: "back", and silence). The clip
// goes on where the song is, as loud as before.
namespace devback192e
{
using namespace lynx;

// (the rig of tests/ClipFollow192dTests.inc, round 192d: a 20 s sweep on channel 0, one long clip of it)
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

} // namespace devback192e

TEST (devback192e_a_clip_in_progress_plays_on_after_the_device_starts_again)
{
    using namespace devback192e;
    Rig rig (0);
    Publisher publisher (rig.factories);
    const auto* current = publisher.publish (rig.song);
    RackRenderer renderer;
    renderer.prepare (rate, 2048);
    std::vector<float> l (block), r (block), out;
    int k = 0;
    const auto play = [&] (int blocks) {
        for (int i = 0; i < blocks; ++i, ++k)
        {
            renderer.process (current, true, k * block * rig.tps, block, l.data(), r.data());
            out.insert (out.end(), l.begin(), l.end());
        }
    };
    const auto loudest = [&out] (std::size_t from, std::size_t to) {
        auto p = 0.0f;
        for (auto i = from; i < to && i < out.size(); ++i)
            p = std::max (p, std::abs (out[i]));
        return p;
    };
    play (100);
    const auto before = loudest (out.size() - 20 * block, out.size());
    renderer.prepare (rate, 2048); // (AudioProcessorPlayer::audioDeviceAboutToStart -> ChannelRackProcessor::prepareToPlay)
    const auto at = out.size();
    play (60);
    const auto after = loudest (at + 20 * block, out.size());
    std::printf ("  before %.3f, after the device started again %.3f\n", before, after);
    CHECK (before > 0.1f);
    CHECK (after > 0.9f * before && after < 1.1f * before);
}
