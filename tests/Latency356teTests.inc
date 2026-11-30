// Round 190te (issue #356, a LYNX extra: core/LatencyTransport.h): an effect slot after slots that add latency is told
// the song position of its own audio. The play head of hosted plugins reads hostPlayHeadTick (engine/PluginHost.cpp
// TimelinePlayHead; --latency356test checks VST3 / CLAP / VST2 / JSFX in LYNX's process and in their own), LYNX's own
// synced effects Effect::setSongPosition. Off (FL's way, the Pattern layout's default) nothing changes.

#include "core/LatencyTransport.h"

namespace latency356te
{
using namespace lynx;

// what a slot saw at each block: the lag the renderer set, the play head's position (ticks) and the song position
struct Seen
{
    std::vector<int> late;
    std::vector<double> head, song;
};

struct Probe final : Effect
{
    explicit Probe (std::shared_ptr<Seen> s) : seen (std::move (s)) {}
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void setSongPosition (double ticks) noexcept override { song = ticks; }
    void process (float*, float*, int, const EffectParams&, double) noexcept override
    {
        seen->late.push_back (hostLatencyShift());
        seen->head.push_back (hostPlayHeadTick());
        seen->song.push_back (song);
    }
    std::shared_ptr<Seen> seen;
    double song = -1.0;
};

class Latent final : public Effect
{
public:
    explicit Latent (int samples) : latency (samples), line (samples) {}
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float* l, float* r, int n, const EffectParams&, double) noexcept override { line.process (l, r, n); }
    int latencySamples() const noexcept override { return latency; }

private:
    int latency;
    DelayLine line;
};

EffectSlot plugin (const std::string& id)
{
    EffectSlot fx;
    fx.kind = EffectKind::plugin;
    fx.plugin.id = id;
    fx.smartDisable = false;
    return fx;
}

// a channel into insert `insert`, the current pattern one quarter long (24000 samples at 120 BPM, 48 kHz)
Song song (int inserts, int insert)
{
    Song s;
    s.mixer = Song::defaultMixer (inserts + 1);
    s.bpm = 120.0;
    ChannelDef c;
    c.instrument = InstrumentKind::sampler;
    c.samplePath = "impulse";
    c.mixerTrack = insert;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    s.patterns[0].lengthTicks = ppq;
    s.currentPattern = 0;
    s.mode = PlayMode::pattern;
    return s;
}

// "latent<N>" = N samples of latency, "probe" = Probe
RackState::Factories factories (std::shared_ptr<Seen> seen)
{
    RackState::Factories f;
    f.samples = [] (const std::string&) {
        auto d = std::make_shared<SampleData>();
        d->sampleRate = 48000.0;
        d->left.assign (64, 0.0f);
        d->left[0] = 1.0f;
        return std::shared_ptr<const SampleData> (d);
    };
    f.pluginEffects = [seen] (const PluginRef& ref, double) -> std::shared_ptr<Effect> {
        if (ref.id == "probe")
            return std::make_shared<Probe> (seen);
        return std::make_shared<Latent> (std::stoi (ref.id.substr (6)));
    };
    return f;
}

constexpr int block = 256;
constexpr double tps = 120.0 / 60.0 * ppq / 48000.0; // ticks per sample (0.04)

// `blocks` blocks from the song's start (playing), or stopped; the left output of every block too
Seen run (const Song& s, int blocks, bool playing = true, std::vector<float>* out = nullptr)
{
    auto seen = std::make_shared<Seen>();
    auto state = RackState::build (s, nullptr, 48000.0, factories (seen));
    RackRenderer r;
    r.prepare (48000.0, block);
    std::vector<float> l (block), rr (block);
    for (int b = 0; b < blocks; ++b)
    {
        r.process (state.get(), playing, playing ? b * block * tps : 0.0, block, l.data(), rr.data());
        if (out != nullptr)
            out->insert (out->end(), l.begin(), l.end());
    }
    return *seen;
}

struct Switches // the two extras and the layout, put back
{
    bool pattern = latencytransport::patternOn.load(), other = latencytransport::otherOn.load();
    layoutstyle::Style style = layoutstyle::current();
    ~Switches()
    {
        latencytransport::patternOn = pattern;
        latencytransport::otherOn = other;
        layoutstyle::setCurrent (style);
    }
};
} // namespace latency356te

TEST (latency356te_tick_late)
{
    using namespace lynx;
    HostTimeline t;
    t.tick = 100.0;
    t.ticksPerSample = 0.04;
    // no lag: tickAt itself (bit for bit)
    CHECK (t.tickLate (0, 0) == t.tickAt (0) && t.tickLate (17, 0) == t.tickAt (17) && t.tickLate (17, -5) == t.tickAt (17));
    CHECK (std::abs (t.tickLate (0, 500) - 80.0) < 1.0e-9);  // 500 samples = 20 ticks earlier
    CHECK (std::abs (t.tickLate (100, 500) - 84.0) < 1.0e-9); // (a generator's block later in the chunk)
    // stopped: nothing to shift
    t.ticksPerSample = 0.0;
    CHECK (t.tickLate (0, 500) == 100.0);
    t.ticksPerSample = 0.04;
    // before the song's start: below 0, as a count-in
    t.tick = 4.0;
    CHECK (std::abs (t.tickLate (0, 500) + 16.0) < 1.0e-9);
    // a loop 0…960: just after a wrap the late audio is the end of the pass before
    t.wrapAt = 960.0;
    t.wrapTo = 0.0;
    CHECK (std::abs (t.tickLate (0, 500) + 16.0) < 1.0e-9); // (first pass: no wrap yet)
    t.passedWrap = true;
    CHECK (std::abs (t.tickLate (0, 500) - 944.0) < 1.0e-9);
    CHECK (std::abs (t.tickLate (0, 50) - 2.0) < 1.0e-9); // (past the wrap already)
    // a chunk across the wrap: the late audio is still before it, or after it once the lag is passed too
    t.tick = 950.0;
    t.passedWrap = false;
    CHECK (std::abs (t.tickLate (300, 100) - 958.0) < 1.0e-9);
    CHECK (std::abs (t.tickLate (400, 100) - 2.0) < 1.0e-9);
    CHECK (std::abs (t.tickAt (400) - 6.0) < 1.0e-9);
    // a loop 480…960 and a lag longer than the loop: never before the loop's start
    t.tick = 490.0;
    t.wrapTo = 480.0;
    t.passedWrap = true;
    CHECK (std::abs (t.tickLate (0, 500) - 950.0) < 1.0e-9);
    CHECK (t.tickLate (0, 20000) == 480.0);
    // the thread's lag reaches the play head's position
    setHostLatencyShift (0);
    CHECK (hostPlayHeadTick() == hostTimeline().tickAt (hostBlockOffset()));
}

TEST (latency356te_slots_told_their_audio_position)
{
    using namespace lynx;
    using namespace latency356te;
    const Switches keep;
    layoutstyle::setCurrent (layoutstyle::Style::pattern);
    // defaults: off in the Pattern (FL) layout, on in Clip-launch and Simple
    CHECK (! latencytransport::patternOn.load() && latencytransport::otherOn.load() && ! latencytransport::enabled());
    CHECK (latencytransport::slotLate (true, 300, 7) == 300 && latencytransport::slotLate (false, 300, 7) == 7
           && latencytransport::slotLate (true, -20, 0) == 0);

    // insert 1: a 100-sample latent effect, then the probe; 200 blocks (two passes of the one-quarter pattern)
    auto s = song (1, 1);
    s.mixer[1].effects = { plugin ("latent100"), plugin ("probe") };
    std::vector<float> offAudio, onAudio;
    const auto off = run (s, 200, true, &offAudio);
    CHECK (off.late.size() == 200);
    bool exact = true;
    for (int b = 0; b < 200; ++b)
        exact = exact && off.late[(std::size_t) b] == 0 && off.head[(std::size_t) b] == std::fmod (b * block * tps, (double) ppq)
                && off.song[(std::size_t) b] == b * block * tps;
    CHECK (exact); // off: the insert's position, as FL

    latencytransport::patternOn = true;
    const auto on = run (s, 200, true, &onAudio);
    CHECK (on.late.size() == 200 && onAudio == offAudio); // (the position moves; this probe's sound doesn't)
    bool late = true, head = true, songs = true, wrapped = false;
    for (int b = 0; b < 200; ++b)
    {
        const auto start = b * block * tps;
        const auto position = std::fmod (start, (double) ppq);
        auto expected = position - 100 * tps;
        if (expected < 0.0 && start >= ppq) // (after the first pass: the end of the pass before)
        {
            expected += ppq;
            wrapped = true;
        }
        late = late && on.late[(std::size_t) b] == 100;
        head = head && std::abs (on.head[(std::size_t) b] - expected) < 1.0e-9;
        songs = songs && std::abs (on.song[(std::size_t) b] - std::max (0.0, start - 100 * tps)) < 1.0e-9;
    }
    CHECK (late && head && songs && wrapped);
    if (! (late && head && songs && wrapped))
        for (int b : { 0, 1, 2, 93, 94, 95 })
            std::printf ("  block %d: late %d head %.6f song %.6f\n", b, on.late[(std::size_t) b], on.head[(std::size_t) b], on.song[(std::size_t) b]);
    CHECK (on.head[0] < 0.0 && std::abs (on.head[0] + 4.0) < 1.0e-9); // (the first block: 100 samples before the start)

    // stopped: the position stands, nothing is shifted
    const auto stopped = run (s, 4, false);
    CHECK (stopped.late.size() == 4 && stopped.late[0] == 0 && stopped.late[3] == 0);

    // two latent slots in front: their sum; the probe first: nothing
    s.mixer[1].effects = { plugin ("latent100"), plugin ("latent30"), plugin ("probe") };
    CHECK (run (s, 2).late == std::vector<int> ({ 130, 130 }));
    s.mixer[1].effects = { plugin ("probe"), plugin ("latent100") };
    CHECK (run (s, 2).late == std::vector<int> ({ 0, 0 }));
    // a bypassed latent slot adds nothing (the PDC leaves it out too)
    s.mixer[1].effects = { plugin ("latent100"), plugin ("probe") };
    s.mixer[1].effects[0].enabled = false;
    CHECK (run (s, 2).late == std::vector<int> ({ 0, 0 }));
    s.mixer[1].effects[0].enabled = true;

    // the insert's own input late (a latent insert routed into it): the PDC plan's lag counts it
    auto routed = song (2, 2);
    routed.mixer[2].effects = { plugin ("latent100") };
    routed.mixer[2].toMaster = false;
    routed.mixer[2].sends = { MixerSend { 1, 1.0f } };
    routed.mixer[1].effects = { plugin ("probe") };
    CHECK (run (routed, 2).late == std::vector<int> ({ 100, 100 }));
    // FL's automatic PDC off: nothing aligns the insert's inputs; the slots in front of it on its insert still count
    routed.autoPdc = false;
    CHECK (run (routed, 2).late == std::vector<int> ({ 0, 0 }));
    s.autoPdc = false;
    CHECK (run (s, 2).late == std::vector<int> ({ 100, 100 }));
    s.autoPdc = true;

    // the layout picks the switch: Clip-launch and Simple follow "…Other" (on by default)
    latencytransport::patternOn = false;
    layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
    CHECK (run (s, 2).late == std::vector<int> ({ 100, 100 }));
    layoutstyle::setCurrent (layoutstyle::Style::simple);
    CHECK (run (s, 2).late == std::vector<int> ({ 100, 100 }));
    latencytransport::otherOn = false;
    CHECK (run (s, 2).late == std::vector<int> ({ 0, 0 }));
    layoutstyle::setCurrent (layoutstyle::Style::pattern);
    latencytransport::patternOn = true;
    CHECK (run (s, 2).late == std::vector<int> ({ 100, 100 }));
    // after the render: no lag left on this thread
    CHECK (hostLatencyShift() == 0);
}

TEST (latency356te_extras_defaults)
{
    using namespace lynx;
    // an FL project can sound different with it on: off in the Pattern layout (and FL-exact), on in the other two
    CHECK (! extras::defaultOn ("plugins.latencyTransport") && ! extras::flExactOn ("plugins.latencyTransport"));
    CHECK (extras::defaultOn ("plugins.latencyTransportOther") && ! extras::flExactOn ("plugins.latencyTransportOther")
           && ! extras::defaultOnBefore0132 ("plugins.latencyTransportOther"));
    int listed = 0;
    for (const auto& item : extras::items)
        if (item.id == "plugins.latencyTransport" || item.id == "plugins.latencyTransportOther")
            listed += item.section == "Plugins" ? 1 : 0;
    CHECK (listed == 2);
}

// Round 190te, issue #357: FL's "Route selected channels starting from this track" (Ctrl+Shift+L) routes each channel
// to its own insert from the selected one on and names and colours each insert after its channel; Ctrl+L (all to this
// track) leaves the insert's name and colour alone
TEST (round190te_357_route_starting_here_names_inserts)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mixer = Song::defaultMixer (4);
    song.channels.resize (3);
    song.channels[0].name = "Kick";
    song.channels[1].name = "Clap";
    song.channels[2].name = "Hat";
    song.channels[1].colour = 0xff336699u;
    song.channels[2].colour = 0xff996633u;
    const auto inserts = mixerops::linkChannels (song, { 1, 2 }, 3, true);
    CHECK ((inserts == std::vector<int> { 3, 4 }) && song.mixer.size() == 5);
    CHECK (song.mixer[3].name == "Clap" && song.mixer[4].name == "Hat" && song.mixer[3].colour == 0xff336699u && song.mixer[4].colour == 0xff996633u);
    const auto before = song.mixer[1];
    mixerops::linkChannels (song, { 0, 2 }, 1, false);
    CHECK (song.channels[0].mixerTrack == 1 && song.channels[2].mixerTrack == 1 && song.mixer[1].name == before.name && song.mixer[1].colour == before.colour);
    // from the Master: everything to the Master, nothing renamed
    mixerops::linkChannels (song, { 1 }, 0, true);
    CHECK (song.channels[1].mixerTrack == 0 && song.mixer[0].name == Song::defaultMixer (1)[0].name);
}
