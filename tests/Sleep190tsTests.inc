// Round 190ts (0.1.33 block E, "Patcher racks use CPU while stopped"): sleep while stopped (patcher::Graph::setStoppedSleep,
// RackRenderer::setStoppedSleep). Only the live engine allows it, only while stopped; LYNX's own devices sleep once their
// input and output stayed silent past their tail, hosted plugins and analysers never do, a note wakes everything at once.

namespace sleep190ts
{
// a hosted plugin stand-in (an effect slot of kind `plugin`) that counts its calls
struct CountingPlugin final : lynx::Effect
{
    long processed = 0;
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float*, float*, int n, const lynx::EffectParams&, double) noexcept override { processed += n; }
};

// host -> Fruity Reeverb 2 -> host, and (withPlugin) host -> a hosted plugin -> host beside it
lynx::PatcherDoc reverbDoc (bool withPlugin, int* reverbNode = nullptr, int* pluginNode = nullptr)
{
    using namespace lynx;
    PatcherDoc d;
    auto chain = [&d] (EffectSlot slot) {
        PatchNode n;
        n.effect = std::move (slot);
        const auto node = patcher::addNode (d, n);
        PatchWire in;
        in.from = patchFromHost;
        in.to = node;
        d.wires.push_back (in);
        PatchWire out;
        out.from = node;
        out.to = patchToHost;
        d.wires.push_back (out);
        return node;
    };
    const auto rv = chain (makeEffectSlot (EffectKind::reeverb2));
    if (reverbNode != nullptr)
        *reverbNode = rv;
    if (withPlugin)
    {
        auto p = makeEffectSlot (EffectKind::plugin);
        p.plugin.id = "VST3-Counting";
        p.plugin.name = "Counting";
        const auto pn = chain (p);
        if (pluginNode != nullptr)
            *pluginNode = pn;
    }
    return d;
}

lynx::patcher::Factories factories (std::shared_ptr<CountingPlugin>& plugin)
{
    auto f = lynx::patcher::builtInFactories (44100.0);
    auto builtIn = f.effect;
    f.effect = [builtIn, &plugin] (const lynx::EffectSlot& slot) -> std::shared_ptr<lynx::Effect> {
        if (slot.kind == lynx::EffectKind::plugin)
            return plugin = std::make_shared<CountingPlugin>();
        return builtIn (slot);
    };
    return f;
}

float peakOf (const std::vector<float>& l, const std::vector<float>& r)
{
    float p = 0.0f;
    for (std::size_t i = 0; i < l.size(); ++i)
        p = std::max (p, std::max (std::abs (l[i]), std::abs (r[i])));
    return p;
}
} // namespace sleep190ts

// stopped, the reverb's tail rings out bit for bit as without the sleep; once it has been silent long enough the graph is
// skipped (asleep), never before the tail has fallen below -96 dBFS; a hosted plugin node keeps the graph awake and keeps
// being called; a loud input wakes the graph in the same block
TEST (sleep190ts_patcher_graph_sleeps_after_the_tail_and_wakes_at_once)
{
    using namespace lynx;
    std::shared_ptr<sleep190ts::CountingPlugin> plugin, unused;
    const auto doc = sleep190ts::reverbDoc (false);
    patcher::Graph sleeping (doc, 44100.0, sleep190ts::factories (unused)), reference (doc, 44100.0, sleep190ts::factories (unused));
    sleeping.setStoppedSleep (true);
    std::vector<float> a (256), b (256), c (256), d (256);
    int lastLoud = -1, asleepAt = -1, firstDiff = -1;
    for (int block = 0; block < 1400 && asleepAt < 0; ++block) // (~8 s)
    {
        for (int i = 0; i < 256; ++i)
            a[(std::size_t) i] = b[(std::size_t) i] = c[(std::size_t) i] = d[(std::size_t) i]
                = block < 20 ? 0.5f * std::sin (0.07f * (float) (block * 256 + i)) : 0.0f; // a burst, then silence
        sleeping.process (a.data(), b.data(), nullptr, nullptr, a.data(), b.data(), 256, 120.0);
        reference.process (c.data(), d.data(), nullptr, nullptr, c.data(), d.data(), 256, 120.0);
        if (sleep190ts::peakOf (c, d) >= 1.5849e-5f)
            lastLoud = block;
        if (sleeping.asleep())
            asleepAt = block;
        if (firstDiff < 0 && ! (a == c && b == d))
            firstDiff = block;
    }
    CHECK (firstDiff < 0 || firstDiff > lastLoud); // the very same samples while the tail can be heard
    CHECK (lastLoud > 40);                 // the reverb's tail rang after the burst
    CHECK (asleepAt > lastLoud);           // asleep only after it
    CHECK (asleepAt >= 0 && asleepAt < 1400);
    // a loud input: awake in that block, and it sounds
    for (int i = 0; i < 256; ++i)
        a[(std::size_t) i] = b[(std::size_t) i] = 0.5f * std::sin (0.07f * (float) i);
    sleeping.process (a.data(), b.data(), nullptr, nullptr, a.data(), b.data(), 256, 120.0);
    CHECK (! sleeping.asleep());
    CHECK (sleep190ts::peakOf (a, b) > 0.01f);

    // with a hosted plugin beside it: never asleep, and the plugin is called at every block
    const auto withPlugin = sleep190ts::reverbDoc (true);
    patcher::Graph g (withPlugin, 44100.0, sleep190ts::factories (plugin));
    g.setStoppedSleep (true);
    std::fill (a.begin(), a.end(), 0.0f);
    std::fill (b.begin(), b.end(), 0.0f);
    for (int block = 0; block < 1400; ++block)
    {
        g.process (a.data(), b.data(), nullptr, nullptr, a.data(), b.data(), 256, 120.0);
        CHECK (! g.asleep());
    }
    CHECK (plugin != nullptr && plugin->processed == 1400L * 256);
}

// not allowed (playing, an export, any renderer that never says so): no node ever sleeps, the samples are the ones of a
// graph that never heard of it, also after the sleep was allowed and taken back
TEST (sleep190ts_patcher_graph_never_sleeps_unless_allowed)
{
    using namespace lynx;
    std::shared_ptr<sleep190ts::CountingPlugin> unused;
    const auto doc = sleep190ts::reverbDoc (false);
    patcher::Graph g (doc, 44100.0, sleep190ts::factories (unused)), reference (doc, 44100.0, sleep190ts::factories (unused));
    g.setStoppedSleep (true);
    g.setStoppedSleep (false); // (playing again before anything slept)
    std::vector<float> a (256), b (256), c (256), d (256);
    bool identical = true;
    for (int block = 0; block < 1400; ++block)
    {
        for (int i = 0; i < 256; ++i)
            a[(std::size_t) i] = b[(std::size_t) i] = c[(std::size_t) i] = d[(std::size_t) i]
                = block % 400 < 10 ? 0.4f * std::sin (0.03f * (float) (block * 256 + i)) : 0.0f;
        g.process (a.data(), b.data(), nullptr, nullptr, a.data(), b.data(), 256, 120.0);
        reference.process (c.data(), d.data(), nullptr, nullptr, c.data(), d.data(), 256, 120.0);
        identical = identical && a == c && b == d;
        CHECK (! g.asleep());
    }
    CHECK (identical);
}

// a generator Patcher (an instrument and a reverb inside): stopped, it reports idle once its notes and the reverb's tail
// have ended (the rack then skips its channel); a note wakes it and plays
TEST (sleep190ts_generator_patcher_idles_after_its_tail_and_a_note_plays)
{
    using namespace lynx;
    ChannelDef ch;
    ch.instrument = InstrumentKind::patcher;
    PatchNode gen;
    gen.generator = true;
    gen.channel.instrument = InstrumentKind::synth; // (LYNX's own instrument: says idle when no voice sounds)
    const auto g = patcher::addNode (ch.patcher, gen);
    PatchNode fx;
    fx.effect = makeEffectSlot (EffectKind::reeverb2);
    const auto f = patcher::addNode (ch.patcher, fx);
    PatchWire notes;
    notes.kind = PatchWire::Kind::midi;
    notes.from = patchFromHost;
    notes.to = g;
    ch.patcher.wires.push_back (notes);
    PatchWire a;
    a.from = g;
    a.to = f;
    ch.patcher.wires.push_back (a);
    PatchWire o;
    o.from = f;
    o.to = patchToHost;
    ch.patcher.wires.push_back (o);
    auto inst = patcher::makeInstrument (ch, 44100.0, patcher::builtInFactories (44100.0));
    CHECK (inst != nullptr);
    if (inst == nullptr)
        return;
    inst->prepare (44100.0);
    std::vector<float> l (256), r (256);
    auto render = [&] {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        inst->beginChunk (256);
        inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
        return sleep190ts::peakOf (l, r);
    };
    inst->setStoppedSleep (true);
    inst->noteOn (60, 0.8f);
    float loud = 0.0f;
    for (int b = 0; b < 20; ++b)
        loud = std::max (loud, render());
    CHECK (loud > 0.01f);
    inst->noteOff (60);
    int idleAt = -1;
    for (int b = 0; b < 1600 && idleAt < 0; ++b)
    {
        CHECK (! inst->idle() || b > 0);
        render();
        if (inst->idle())
            idleAt = b;
    }
    CHECK (idleAt > 0);
    inst->noteOn (64, 0.8f);
    CHECK (! inst->idle());
    loud = 0.0f;
    for (int b = 0; b < 8; ++b)
        loud = std::max (loud, render());
    CHECK (loud > 0.01f);
    // not allowed (the transport plays): never idle while the reverb rings, as before
    inst->noteOff (64);
    inst->setStoppedSleep (false);
    for (int b = 0; b < 1600; ++b)
    {
        render();
        CHECK (! inst->idle());
    }
}

// the mixer: stopped, a silent insert's built-in effect stops being run after its hold; an analyser (Wave Candy) and a
// hosted plugin keep running; playing (or a renderer never told to sleep) runs them all
TEST (sleep190ts_mixer_built_ins_sleep_while_stopped_plugins_and_analysers_do_not)
{
    using namespace lynx;
    Song song;
    song.mixer = Song::defaultMixer (1);
    auto plug = makeEffectSlot (EffectKind::plugin);
    plug.plugin.id = "VST3-Counting";
    song.mixer[1].effects = { makeEffectSlot (EffectKind::reeverb2), makeEffectSlot (EffectKind::waveCandy), plug };
    for (auto& e : song.mixer[1].effects)
        e.smartDisable = false; // (FL's per-slot smart disable off, as in most FL projects: only the stopped sleep acts)
    std::shared_ptr<sleep190ts::CountingPlugin> plugin;
    RackState::Factories f;
    f.pluginEffects = [&] (const PluginRef&, double) -> std::shared_ptr<Effect> { return plugin = std::make_shared<sleep190ts::CountingPlugin>(); };
    auto state = RackState::build (song, nullptr, 44100.0, f);
    auto run = [&] (bool sleepAllowed, bool playing, std::array<std::uint64_t, 3>& late) {
        RackRenderer renderer;
        renderer.prepare (44100.0, 2048);
        renderer.setProfiling (true);
        renderer.setStoppedSleep (sleepAllowed);
        std::vector<float> l (256), r (256);
        const auto key = (std::size_t) 1 * maxEffectSlots;
        std::array<std::uint64_t, 3> at6 {};
        for (int block = 0; block < 1400; ++block) // (~8 s)
        {
            renderer.process (state.get(), playing, block * 256.0 * 0.01, 256, l.data(), r.data());
            if (block == 1000)
                for (std::size_t s = 0; s < 3; ++s)
                    at6[s] = renderer.unitTimes().effectNs[key + s].load();
        }
        for (std::size_t s = 0; s < 3; ++s)
            late[s] = renderer.unitTimes().effectNs[key + s].load() - at6[s]; // the last ~2.3 s
    };
    std::array<std::uint64_t, 3> stopped {}, notAllowed {}, playing {};
    const auto calls0 = plugin->processed;
    run (true, false, stopped);
    CHECK (plugin->processed - calls0 == 1400L * 256); // the hosted plugin: every block
    CHECK (stopped[0] == 0u);                          // the reverb: asleep
    CHECK (stopped[1] > 0u);                           // Wave Candy: runs
    run (false, false, notAllowed);
    CHECK (notAllowed[0] > 0u && notAllowed[1] > 0u);
    run (true, true, playing);
    CHECK (playing[0] > 0u && playing[1] > 0u);
}
