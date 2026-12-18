// Round 191a (190zu's owner decision 3, item 2): hosted VST3 / CLAP / VST2 plugins in RackState::unitSplit. A LYNX song
// whose units are all at revision 23 or later now plays a hosted plugin's automated parameters inside the plugin's own
// unit — its parameters set at each grid point before its sub-range, a sample-accurate plugin's timed changes queued per
// sub-range as the old 128-sample piece there queued them — while the rest of the mix renders the block whole. Proven
// with stand-in "plugins" that put their parameter on their output and apply timed changes where the host says (an
// effect from hostBlockOffset(), as PluginEffect's TimedParameterQueue::Scope; an instrument from the samples rendered
// in the chunk so far, as PluginInstrument's blockClock): (1) the new law renders the old law's samples bit for bit at
// any device block, timed or not; (2) revision 22 and FL projects keep the old law; (3) a routed hosted slot keeps the
// old grid for the song.

namespace engine191a
{
using namespace lynx;

// a hosted effect stand-in: its output is parameter 0; timed changes at offsets counted from hostBlockOffset()
struct HostedDc final : Effect
{
    float level = 0.0f;
    bool timed = true;
    std::vector<std::pair<int, float>> pending; // (offset in the chunk, value)
    int timedCalls = 0;
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    bool takesTimedParameters() const noexcept override { return timed; }
    void setParameter (int index, float value) noexcept override
    {
        if (index == 0)
            level = value;
    }
    std::uint64_t added = ~std::uint64_t { 0 };
    void setParameterAt (int index, float value, int offset) noexcept override
    {
        if (const auto now = hostTimeline().chunk.load(); now != added) // (a new chunk drops the last one's: TimedParameterQueue::add)
        {
            added = now;
            pending.clear();
        }
        if (index == 0)
            pending.push_back ({ offset, value });
        ++timedCalls;
    }
    void process (float* left, float* right, int n, const EffectParams&, double) noexcept override
    {
        if (hostTimeline().chunk.load() != added)
            pending.clear();
        const auto from = hostBlockOffset();
        for (int i = 0; i < n; ++i)
        {
            for (const auto& [at, v] : pending)
                if (at == from + i)
                    level = v;
            left[i] = right[i] = level;
        }
    }
};

// a hosted instrument stand-in: its output is parameter 0 (times the channel's gains); timed changes counted from the
// chunk's first sample (the samples rendered in this chunk so far: PluginInstrument's blockClock)
struct HostedSynth final : Instrument
{
    float level = 0.0f;
    bool timed = true;
    std::vector<std::pair<int, float>> pending;
    std::uint64_t chunk = ~std::uint64_t { 0 };
    int done = 0;
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    bool takesTimedParameters() const noexcept override { return timed; }
    void setParameter (int index, float value) noexcept override
    {
        if (index == 0)
            level = value;
    }
    std::uint64_t added = ~std::uint64_t { 0 };
    void setParameterAt (int index, float value, int offset) noexcept override
    {
        if (const auto now = hostTimeline().chunk.load(); now != added)
        {
            added = now;
            pending.clear();
        }
        if (index == 0)
            pending.push_back ({ offset, value });
    }
    void render (float* left, float* right, int n, float gl, float gr) noexcept override
    {
        const auto now = hostTimeline().chunk.load();
        if (now != chunk)
        {
            chunk = now;
            done = 0;
            if (now != added)
                pending.clear();
        }
        for (int i = 0; i < n; ++i)
        {
            for (const auto& [at, v] : pending)
                if (at == done + i)
                    level = v;
            left[i] += level * gl;
            right[i] += level * gr;
        }
        done += n;
    }
};

struct Rendered
{
    std::vector<float> left, right;
    bool unitSplit = false;
    std::uint64_t points = 0;
    bool operator== (const Rendered& o) const { return left == o.left && right == o.right; }
};

// a song with a hosted instrument on channel 0 (insert 1) and a hosted effect on insert 2, both automated by clips:
// a ramp, steps off the grid (Hold) and a ramp again
inline Song hostedSong (bool effectOnly = false)
{
    Song s;
    s.bpm = 120.0;
    s.mode = PlayMode::song;
    s.mixer = Song::defaultMixer (3);
    ChannelDef c;
    c.instrument = InstrumentKind::plugin;
    c.plugin.id = "CLAP-Synth";
    c.mixerTrack = 1;
    c.name = "Hosted";
    if (! effectOnly)
        s.channels.push_back (c);
    auto slot = makeEffectSlot (EffectKind::plugin);
    slot.plugin.id = "CLAP-Dc";
    slot.smartDisable = false;
    s.mixer[2].effects = { slot };
    const auto automate = [&s] (AutomationTarget target, int row) {
        Automation a;
        a.target = target;
        const auto p = [] (std::int64_t tick, float v, int mode) {
            AutomationPoint x;
            x.tick = tick;
            x.value = v;
            x.mode = (std::uint8_t) mode;
            return x;
        };
        a.points = { p (0, 0.1f, 0), p (ppq, 0.9f, flcurve::hold), p (ppq + ppq / 3 + 7, 0.3f, flcurve::hold),
                     p (2 * ppq + 13, 0.6f, 0), p (4 * ppq, 0.2f, 0) };
        s.automations.push_back (a);
        Clip clip;
        clip.kind = ClipKind::automation;
        clip.automation = (int) s.automations.size() - 1;
        clip.track = row;
        clip.length = 6 * ppq;
        s.playlist.push_back (clip);
    };
    if (! effectOnly)
        automate ({ AutomationTargetKind::channelParam, 0, 0, 0 }, 3);
    automate ({ AutomationTargetKind::effectParam, 2, 0, 0 }, 4);
    return s;
}

inline void revisions (Song& s, int rev)
{
    for (auto& c : s.channels)
        c.engineRev = rev;
    for (auto& t : s.mixer)
        for (auto& slot : t.effects)
            slot.engineRev = rev;
}

inline Rendered render (const Song& s, int block, bool law, bool timed, double seconds = 2.6)
{
    Rendered out;
    std::unique_ptr<const RackState> state;
    {
        const engine190zuA::Law scope (law);
        RackState::Factories f;
        f.pluginEffects = [timed] (const PluginRef&, double) -> std::shared_ptr<Effect> {
            auto e = std::make_shared<HostedDc>();
            e->timed = timed;
            return e;
        };
        f.pluginInstruments = [timed] (const PluginRef&, double) -> std::shared_ptr<Instrument> {
            auto i = std::make_shared<HostedSynth>();
            i->timed = timed;
            return i;
        };
        state = RackState::build (s, nullptr, 44100.0, f);
    }
    out.unitSplit = state->unitSplit;
    RackRenderer r;
    r.prepare (44100.0, std::max (block, 512));
    MeterBank meters;
    LiveEventQueue live;
    const auto blocks = (int) (seconds * 44100.0 / block);
    out.left.assign ((std::size_t) blocks * (std::size_t) block, 0.0f);
    out.right.assign (out.left.size(), 0.0f);
    const auto tps = ticksPerSample (s.bpm, 44100.0);
    for (int b = 0; b < blocks; ++b)
        r.process (state.get(), true, (double) b * block * tps, block, out.left.data() + (std::size_t) b * (std::size_t) block,
                   out.right.data() + (std::size_t) b * (std::size_t) block, &live, &meters, nullptr);
    out.points = r.subPointCount();
    return out;
}

inline int distinctLevels (const Rendered& x)
{
    std::set<float> v (x.left.begin(), x.left.end());
    return (int) v.size();
}
} // namespace engine191a

// (1) the new law puts a hosted plugin's values where the old law did — bit for bit at any device block, with and without
// sample-accurate changes — while the song takes the new law
TEST (engine191a_hosted_plugins_move_inside_their_units_on_the_old_grid)
{
    using namespace lynx;
    using namespace engine191a;
    for (const auto effectOnly : { true, false })
    {
        const auto song = hostedSong (effectOnly);
        for (const auto timed : { true, false })
            for (const auto block : { 64, 256, 441, 512, 1024 })
            {
                const auto on = render (song, block, true, timed), off = render (song, block, false, timed);
                CHECK (on.unitSplit && ! off.unitSplit);
                CHECK (on.points > 0 || block <= 128);
                CHECK (distinctLevels (off) > (timed ? 40 : 20)); // (the values move: steps and ramps are heard)
                CHECK (on == off);
                if (! (on == off))
                {
                    std::size_t first = 0;
                    while (first < on.left.size() && on.left[first] == off.left[first])
                        ++first;
                    std::printf ("  effectOnly %d timed %d block %d: first difference at %zu (%.6f vs %.6f)\n", (int) effectOnly, (int) timed,
                                 block, first, first < on.left.size() ? on.left[first] : 0.0f, first < off.left.size() ? off.left[first] : 0.0f);
                }
            }
    }
}

// (2) revision 22 and FL's timing keep the old law (the bindings are not split; the samples are the law-off ones)
TEST (engine191a_hosted_plugins_keep_the_old_law_below_23_and_in_fl_projects)
{
    using namespace lynx;
    using namespace engine191a;
    auto old = hostedSong();
    revisions (old, 22);
    const auto a = render (old, 441, true, true), b = render (old, 441, false, true);
    CHECK (! a.unitSplit && ! b.unitSplit);
    CHECK (a == b);
    auto fl = hostedSong();
    fl.flAutomationPpq = 96; // (FL's per-tick automation timing: an imported FL project)
    const auto c = render (fl, 441, true, true);
    CHECK (! c.unitSplit);
}

// (3) a hosted effect whose output goes to another insert (its Connections) keeps the old grid for the song
TEST (engine191a_a_routed_hosted_slot_keeps_the_old_grid)
{
    using namespace lynx;
    using namespace engine191a;
    auto s = hostedSong (true);
    // the Patcher (its own parameter paths) is still not split: a binding of a Patcher slot keeps the grid
    auto patched = s;
    patched.mixer[2].effects[0] = makeEffectSlot (EffectKind::patcher);
    CHECK (! render (patched, 441, true, true).unitSplit);
    // a hosted slot with a side input: not split (it reads another insert at the piece's offsets)
    auto side = s;
    side.mixer[2].effects[0].sidechain = 1;
    CHECK (! render (side, 441, true, true).unitSplit);
}
