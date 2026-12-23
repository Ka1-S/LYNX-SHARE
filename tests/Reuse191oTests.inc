// Round 191o: the engine revision is part of what makes a running effect or instrument reusable (RackState::build). A
// project opened over another one was matched by position, kind and state only: an old project's slot (revision 0) kept the
// engine of the new project before it, and the other way round, so it did not sound as the same project opened fresh (nor
// as its own export, which builds everything new).

namespace reuse191o
{
constexpr int oldRev = 0;

inline lynx::RackState::Factories factories()
{
    lynx::RackState::Factories f;
    f.samples = [] (const std::string&) { return issue311::tone(); };
    return f;
}

inline issue311::Rendered play (const lynx::RackState& state, double bpm, double seconds)
{
    using namespace lynx;
    const int block = 256;
    RackRenderer r;
    r.prepare (issue311::rate, block);
    const auto blocks = (int) (seconds * issue311::rate / block);
    issue311::Rendered out;
    out.left.resize ((std::size_t) blocks * (std::size_t) block);
    out.right.resize (out.left.size());
    const auto tps = ticksPerSample (bpm, issue311::rate);
    for (int b = 0; b < blocks; ++b)
        r.process (&state, true, (double) b * block * tps, block, out.left.data() + (std::size_t) b * (std::size_t) block,
                   out.right.data() + (std::size_t) b * (std::size_t) block);
    return out;
}

inline bool same (const issue311::Rendered& a, const issue311::Rendered& b)
{
    return a.left.size() == b.left.size() && std::memcmp (a.left.data(), b.left.data(), a.left.size() * sizeof (float)) == 0
           && std::memcmp (a.right.data(), b.right.data(), a.right.size() * sizeof (float)) == 0;
}

// `after` opened over `before` (nothing played in between: only what was built differs) against `after` built new
struct Result
{
    bool same = false, steady = false, audible = false; // steady: two new builds give the same samples; audible: the revisions differ
};

inline Result openedOver (const lynx::Song& before, const lynx::Song& after, double seconds)
{
    using namespace lynx;
    const auto f = factories();
    const auto first = RackState::build (before, nullptr, issue311::rate, f);
    const auto live = RackState::build (after, first.get(), issue311::rate, f);
    const auto fresh = RackState::build (after, nullptr, issue311::rate, f), again = RackState::build (after, nullptr, issue311::rate, f);
    const auto a = play (*live, after.bpm, seconds), b = play (*fresh, after.bpm, seconds);
    const auto other = RackState::build (before, nullptr, issue311::rate, f);
    return { same (a, b), same (b, play (*again, after.bpm, seconds)), ! same (b, play (*other, after.bpm, seconds)) };
}

inline lynx::Song withSlot (const lynx::EffectSlot& slot)
{
    auto s = issue311::song (issue311::sampler());
    s.channels[0].mixerTrack = 1;
    while (s.mixer.size() < 2)
        s.mixer.emplace_back();
    s.mixer[0].effects.clear();
    s.mixer[1].effects.clear();
    s.mixer[1].effects.push_back (slot);
    return s;
}

inline lynx::EffectSlot slotOf (lynx::EffectKind kind, int rev)
{
    auto slot = lynx::makeEffectSlot (kind);
    slot.engineRev = rev;
    return slot;
}

inline lynx::PatcherDoc docWith (const lynx::EffectSlot& slot)
{
    using namespace lynx;
    PatcherDoc doc;
    PatchNode node;
    node.effect = slot;
    doc.nodes = { node };
    PatchWire in, out;
    in.from = patchFromHost;
    in.to = 0;
    out.from = 0;
    out.to = patchToHost;
    doc.wires = { in, out };
    return doc;
}

struct Hosted final : lynx::Effect
{
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float*, float*, int, const lynx::EffectParams&, double) noexcept override {}
};
struct HostedSynth final : lynx::Instrument
{
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
};
} // namespace reuse191o

// Every effect and instrument of LYNX, an old revision opened over the current one and back
TEST (reuse191o_a_project_opened_over_another_plays_its_own_engine_revision)
{
    using namespace lynx;
    using namespace reuse191o;
    const auto current = EffectSlot {}.engineRev, currentChannel = ChannelDef {}.engineRev;
    int kinds = 0, audible = 0, unsteady = 0, wrong = 0;
    const auto count = [&] (const char* what, const Song& a, const Song& b, double seconds) {
        const auto toOld = openedOver (b, a, seconds), toNew = openedOver (a, b, seconds);
        ++kinds;
        audible += toOld.audible || toNew.audible;
        unsteady += ! toOld.steady || ! toNew.steady;
        const auto bad = (toOld.steady && ! toOld.same) || (toNew.steady && ! toNew.same);
        if (bad || ! toOld.steady || ! toNew.steady)
            std::printf ("  %s: %s%s%s\n", what, toOld.steady && ! toOld.same ? "old over new differs " : "", toNew.steady && ! toNew.same ? "new over old differs " : "",
                         ! toOld.steady || ! toNew.steady ? "(two new builds differ: not compared)" : "");
        wrong += bad;
        CHECK (! bad);
    };
    for (int k = 0; k <= (int) lastEffectKind; ++k)
    {
        const auto kind = (EffectKind) k;
        if (kind == EffectKind::plugin || kind == EffectKind::patcher || kind == EffectKind::parallel || kind == EffectKind::hardwareInsert)
            continue;
        count (effectInfo (kind).name, withSlot (slotOf (kind, oldRev)), withSlot (slotOf (kind, current)), 0.75);
    }
    const auto effects = kinds, audibleEffects = audible;
    for (int k = 0; k <= (int) InstrumentKind::lynxModel; ++k)
    {
        const auto kind = (InstrumentKind) k;
        if (kind == InstrumentKind::plugin || kind == InstrumentKind::patcher)
            continue;
        ChannelDef c;
        if (auto made = banks::defaultChannel (kind, {}))
            c = *made;
        c.instrument = kind;
        if (kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip || kind == InstrumentKind::granulizer || kind == InstrumentKind::wavetraveller
            || kind == InstrumentKind::fruityslicer || kind == InstrumentKind::slicex)
            c.samplePath = "tone.wav";
        auto a = issue311::song (c), b = a;
        a.channels[0].engineRev = oldRev;
        b.channels[0].engineRev = currentChannel;
        count (("instrument " + std::to_string (k)).c_str(), a, b, 0.75);
    }
    std::printf ("  %d effects (%d sound different between the revisions), %d instruments (%d); %d not steady, %d wrong\n", effects, audibleEffects,
                 kinds - effects, audible - audibleEffects, unsteady, wrong);
    CHECK (audibleEffects >= 5); // (Corrode, Timeprism...: the sweep hears revisions)
    // inside a Patcher and a Parallel container
    {
        const auto patcher = [] (int rev) {
            auto slot = makeEffectSlot (EffectKind::patcher);
            slot.patcher = docWith (slotOf (EffectKind::corrode, rev));
            return withSlot (slot);
        };
        const auto parallel = [] (int rev) {
            auto slot = makeEffectSlot (EffectKind::parallel);
            EffectBranch branch;
            branch.chain.push_back (slotOf (EffectKind::corrode, rev));
            slot.branches = { branch };
            return withSlot (slot);
        };
        CHECK (openedOver (patcher (current), patcher (oldRev), 0.75).audible);
        CHECK (openedOver (parallel (current), parallel (oldRev), 0.75).audible);
        count ("in a Patcher", patcher (oldRev), patcher (current), 0.75);
        count ("in a Parallel container", parallel (oldRev), parallel (current), 0.75);
    }
}

// What must go on running: an edit keeps its engine, and a hosted plugin its instance whatever the revision says
TEST (reuse191o_edits_and_hosted_plugins_keep_their_engine)
{
    using namespace lynx;
    using namespace reuse191o;
    auto f = factories();
    int made = 0;
    f.pluginEffects = [&made] (const PluginRef&, double) { ++made; return std::make_shared<Hosted>(); };
    f.pluginInstruments = [&made] (const PluginRef&, double) { ++made; return std::make_shared<HostedSynth>(); };
    auto s = withSlot (slotOf (EffectKind::corrode, 0));
    auto hosted = makeEffectSlot (EffectKind::plugin);
    hosted.plugin.id = "VST3-Test";
    s.mixer[1].effects.push_back (hosted);
    auto inPatcher = makeEffectSlot (EffectKind::patcher);
    inPatcher.patcher = docWith (hosted);
    s.mixer[1].effects.push_back (inPatcher);
    ChannelDef synth;
    synth.instrument = InstrumentKind::plugin;
    synth.plugin.id = "VST3-Synth";
    s.channels.push_back (synth);
    const auto first = RackState::build (s, nullptr, issue311::rate, f);
    CHECK (made == 3);
    // an edit: a knob, the channel's name
    auto edited = s;
    edited.mixer[1].effects[0].params[0] = 0.9f;
    edited.channels[0].name = "Edited";
    const auto second = RackState::build (edited, first.get(), issue311::rate, f);
    CHECK (second->effects[1][0] == first->effects[1][0] && second->instruments[0] == first->instruments[0] && made == 3);
    // another revision: LYNX's own start new, the hosted ones stay (their live settings are in the instance)
    auto other = edited;
    for (std::size_t i = 0; i < other.mixer[1].effects.size(); ++i)
        other.mixer[1].effects[i].engineRev = 7;
    other.mixer[1].effects[2].patcher.nodes[0].effect.engineRev = 7;
    for (std::size_t c = 0; c < other.channels.size(); ++c)
        other.channels[c].engineRev = 7;
    const auto third = RackState::build (other, second.get(), issue311::rate, f);
    CHECK (third->effects[1][0] != second->effects[1][0]);
    CHECK (third->instruments[0] != second->instruments[0]);
    CHECK (third->effects[1][1] == second->effects[1][1] && third->effects[1][2] == second->effects[1][2] && third->instruments[1] == second->instruments[1]);
    CHECK (made == 3);
}

// SnapshotExchange hands the old snapshot back before the new one is played: the message thread may have freed it by then.
// The renderer read its channel count when a channel was put in (AddressSanitizer, the device change self-test): here the
// old one is always gone, so a sanitizer build stops at any read of it.
TEST (reuse191o_a_freed_snapshot_is_not_read_when_channels_move)
{
    using namespace lynx;
    using namespace reuse191o;
    const auto f = factories();
    auto before = issue311::song (issue311::sampler());
    before.channels.push_back (issue311::threeOsc());
    before.channels.back().instance.id = 1912;
    before.channels[0].instance.id = 1911;
    auto after = before;
    after.channels.insert (after.channels.begin(), issue311::threeOsc());
    after.channels[0].instance.id = 1913;
    for (auto& n : after.patterns[0].notes)
        ++n.channel;
    const int block = 256;
    const auto tps = ticksPerSample (before.bpm, issue311::rate);
    const auto run = [&] (bool freeFirst) {
        RackRenderer r;
        r.prepare (issue311::rate, block);
        auto a = RackState::build (before, nullptr, issue311::rate, f);
        std::vector<float> l ((std::size_t) block), rr (l), out;
        for (int b = 0; b < 8; ++b)
            r.process (a.get(), true, (double) b * block * tps, block, l.data(), rr.data());
        const auto next = RackState::build (after, a.get(), issue311::rate, f);
        CHECK (next->channelsMoved && next->builtFrom == a->serial);
        if (freeFirst)
            a.reset();
        for (int b = 8; b < 24; ++b)
        {
            r.process (next.get(), true, (double) b * block * tps, block, l.data(), rr.data());
            out.insert (out.end(), l.begin(), l.end());
        }
        return out;
    };
    const auto kept = run (false), freed = run (true);
    CHECK (kept == freed);
    CHECK (std::any_of (kept.begin(), kept.end(), [] (float v) { return v != 0.0f; }));
}

// The same for prepare() (a device change): a block that found no buffers for the new snapshot took it without playing it
TEST (reuse191o_prepare_does_not_read_a_snapshot_that_was_never_followed)
{
    using namespace lynx;
    using namespace reuse191o;
    const auto f = factories();
    const auto before = issue311::song (issue311::sampler());
    auto after = before;
    for (int i = 0; i < 200; ++i) // (more channels than reserved)
        after.channels.push_back (issue311::threeOsc());
    RackRenderer r;
    auto a = RackState::build (before, nullptr, issue311::rate, f);
    r.reserveFor (*a);
    r.prepare (issue311::rate, 256);
    std::vector<float> l (256), rr (256);
    r.process (a.get(), true, 0.0, 256, l.data(), rr.data());
    const auto next = RackState::build (after, a.get(), issue311::rate, f);
    a.reset();
    r.process (next.get(), true, 10.0, 256, l.data(), rr.data()); // (no reserveFor: silence)
    CHECK (std::all_of (l.begin(), l.end(), [] (float v) { return v == 0.0f; }));
    r.prepare (issue311::rate, 256);
    r.reserveFor (*next);
    auto sound = false;
    for (int b = 0; b < 40; ++b)
    {
        r.process (next.get(), true, b * 256 * ticksPerSample (after.bpm, issue311::rate), 256, l.data(), rr.data());
        sound = sound || std::any_of (l.begin(), l.end(), [] (float v) { return v != 0.0f; });
    }
    CHECK (sound);
}
