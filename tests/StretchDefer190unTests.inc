// Round 190un (issue #381): the live engine's deferred stretch renders (core/StretchDefer.h) — the queue's debounce and
// cancel rules, the stretch's cancel hook (core/TimeStretch.h stretchdetail::CancelScope) and RackState::build keeping a
// channel's instrument while its new stretch renders.

namespace stretch190un
{
using namespace lynx;

inline stretchdefer::Render renderOf (int value, int* calls = nullptr)
{
    return [value, calls] (const std::atomic<bool>&) -> stretchdefer::Result {
        if (calls != nullptr)
            ++*calls;
        return std::make_shared<int> (value);
    };
}

inline std::shared_ptr<SampleData> tone (int frames, double rate = 48000.0)
{
    auto d = std::make_shared<SampleData>();
    d->sampleRate = rate;
    d->left.resize ((std::size_t) frames);
    d->right.resize ((std::size_t) frames);
    for (int i = 0; i < frames; ++i)
        d->left[(std::size_t) i] = d->right[(std::size_t) i]
            = (float) (0.3 * std::sin (2.0 * 3.141592653589793 * 220.0 * i / rate) + (i % 12000 < 400 ? 0.5 * std::exp (-(i % 12000) / 60.0) : 0.0));
    return d;
}
} // namespace stretch190un

// a drag asks for a render at every step: only where it stops, once nothing new came for the debounce time, is rendered
TEST (stretch190un_queue_debounces_a_drag)
{
    using namespace lynx;
    using Q = stretchdefer::Queue;
    Q q (150.0);
    for (int k = 0; k < 20; ++k) // 20 steps, 50 ms apart
        CHECK (q.request (7, "bpm" + std::to_string (122 + k), stretch190un::renderOf (k), 50.0 * k) == Q::Answer::deferred);
    CHECK (q.waitingCount() == 1);
    double due = 0.0;
    CHECK (! q.next (950.0 + 149.0, &due).has_value()); // (the last step at 950 ms: due at 1100)
    CHECK (due > 0.0 && due <= 1.0 + 1.0e-9);
    const auto job = q.next (1100.0);
    CHECK (job.has_value() && job->key == "bpm141" && job->channel == 7);
    CHECK (q.counts().started == 1 && q.isRunning());
    CHECK (! q.next (5000.0).has_value()); // (one render at a time)
    // the same request again (another edit's build while it renders): nothing new waits, it stays deferred
    CHECK (q.request (7, "bpm141", stretch190un::renderOf (0), 1200.0) == Q::Answer::deferred);
    CHECK (q.waitingCount() == 0);
    CHECK (q.finished (*job, job->render (*job->cancelled)));
    CHECK (q.idle() && q.hasResults());
    // the build that follows finds it ready; the publish lets it go
    const auto serial = q.beginPublish();
    CHECK (q.request (7, "bpm141", stretch190un::renderOf (0), 1300.0) == Q::Answer::ready);
    q.endPublish (serial);
    CHECK (! q.hasResults());
    CHECK (q.counts().readyHits == 1 && q.counts().kept == 1 && q.counts().cancelled == 0);
}

// a newer request for the channel cancels the render that runs for other settings; its result is thrown away
TEST (stretch190un_queue_cancels_a_superseded_render)
{
    using namespace lynx;
    using Q = stretchdefer::Queue;
    Q q (100.0);
    q.request (1, "a", stretch190un::renderOf (1), 0.0);
    const auto first = q.next (100.0);
    CHECK (first.has_value() && first->key == "a" && ! first->cancelled->load());
    CHECK (q.request (1, "b", stretch190un::renderOf (2), 150.0) == Q::Answer::deferred);
    CHECK (first->cancelled->load()); // (superseded: the stretch loops stop early)
    CHECK (! q.finished (*first, std::make_shared<int> (1))); // (not kept)
    CHECK (! q.hasResults() && q.counts().cancelled == 1);
    CHECK (! q.next (200.0).has_value()); // (b waits for its own debounce: 150 + 100)
    const auto second = q.next (250.0);
    CHECK (second.has_value() && second->key == "b");
    CHECK (q.finished (*second, std::make_shared<int> (2)));
    // a stale result of the channel goes when the channel asks for something else
    CHECK (q.request (1, "c", stretch190un::renderOf (3), 400.0) == Q::Answer::deferred);
    CHECK (! q.hasResults());
    // asking back for a key that is ready, after another channel's requests: still ready
    const auto third = q.next (500.0);
    CHECK (third.has_value() && q.finished (*third, std::make_shared<int> (3)));
    CHECK (q.request (2, "x", stretch190un::renderOf (4), 510.0) == Q::Answer::deferred);
    CHECK (q.request (1, "c", stretch190un::renderOf (3), 520.0) == Q::Answer::ready);
    // a cancelled or failed render (nullptr) is never kept
    const auto fourth = q.next (700.0);
    CHECK (fourth.has_value() && fourth->channel == 2);
    CHECK (! q.finished (*fourth, nullptr));
    // clear: the running render cancelled, everything waiting and every result dropped
    q.request (3, "y", stretch190un::renderOf (5), 800.0);
    const auto fifth = q.next (900.0);
    CHECK (fifth.has_value());
    q.request (4, "z", stretch190un::renderOf (6), 950.0);
    q.clear();
    CHECK (fifth->cancelled->load() && q.waitingCount() == 0 && ! q.hasResults());
}

// results that finish while a build runs stay for the next one; those before it go after it
TEST (stretch190un_queue_keeps_results_across_publishes)
{
    using namespace lynx;
    using Q = stretchdefer::Queue;
    Q q (0.0);
    q.request (1, "a", stretch190un::renderOf (1), 0.0);
    q.request (2, "b", stretch190un::renderOf (2), 0.0);
    auto a = q.next (1.0);
    CHECK (a.has_value() && q.finished (*a, std::make_shared<int> (1)));
    const auto publish = q.beginPublish();
    auto b = q.next (2.0); // (finishes during the publish)
    CHECK (b.has_value() && q.finished (*b, std::make_shared<int> (2)));
    q.endPublish (publish);
    CHECK (q.request (1, "a", stretch190un::renderOf (1), 3.0) == Q::Answer::deferred); // (a went: asked again, rendered again)
    CHECK (q.request (2, "b", stretch190un::renderOf (2), 3.0) == Q::Answer::ready);   // (b stays for the next build)
}

// the stretch's cancel hook: a flag raised before the render gives nothing; a flag that stays down changes nothing
TEST (stretch190un_cancel_scope)
{
    using namespace lynx;
    const auto in = stretch190un::tone (48000 * 2);
    const StretchMap map { { 0.0, 0.0 }, { 48000.0, 52000.0 }, { 96000.0, 110000.0 } };
    const auto plain = timeStretchMapped (*in, map);
    CHECK (plain != nullptr && plain->frames() == 110000);
    {
        std::atomic<bool> flag { false };
        const stretchdetail::CancelScope scope (&flag);
        const auto same = timeStretchMapped (*in, map);
        CHECK (same != nullptr && same->left == plain->left && same->right == plain->right);
        CHECK (! stretchdetail::cancelled());
        flag = true;
        CHECK (stretchdetail::cancelled());
        CHECK (timeStretchMapped (*in, map) == nullptr);
        CHECK (timeStretch (*in, 1.3) == nullptr);
    }
    CHECK (! stretchdetail::cancelled()); // (the scope ended)
}

// RackState::build: a keep-pitch channel whose tempo changed keeps its instrument while deferStretch says its render
// is not ready (marked stale, the speed that fits the new length), and is built anew once it is; exports (no hook) and
// changes beyond the stretch build at once, as before
TEST (stretch190un_build_keeps_the_instrument_while_the_stretch_renders)
{
    using namespace lynx;
    const auto data = stretch190un::tone (48000 * 3);
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer (1);
    ChannelDef ch;
    ch.instrument = InstrumentKind::audioClip;
    ch.samplePath = "/stretch190un/tone.wav";
    ch.mixerTrack = 1;
    ch.sampler.keepPitch = true;
    ch.sampler.stretchBeats = 6.0f; // (3 s at 120 BPM)
    ch.sampler.warp = { { 0.0, 0.0 }, { 1.0, 2.2 }, { 3.0, 6.0 } };
    song.channels.push_back (ch);
    int renders = 0, asked = 0;
    bool ready = false;
    RackState::Factories f;
    f.samples = [data] (const std::string&) { return std::shared_ptr<const SampleData> (data); };
    f.stretchedSamples = [&renders, data] (const std::string&, double ratio, StretchMethod method, double semitones, const StretchMap& map,
                                           const StretchOptions& options) -> std::shared_ptr<const SampleData> {
        ++renders;
        return map.empty() ? timeStretch (*data, ratio, method, semitones, options) : timeStretchMapped (*data, map, method, semitones, options);
    };
    f.deferStretch = [&asked, &ready] (const ChannelDef&, double) {
        ++asked;
        return ! ready;
    };
    const auto first = RackState::build (song, nullptr, 48000.0, f);
    CHECK (renders == 1 && asked == 0 && ! first->stale (0));
    // the tempo moves: kept, stale, no render here
    auto faster = song;
    clipops::followTempo (faster, 130.0);
    const auto second = RackState::build (faster, first.get(), 48000.0, f);
    CHECK (renders == 1 && asked == 1);
    CHECK (second->instruments[0] == first->instruments[0] && second->stale (0));
    CHECK (second->staleSpeed.size() == 1 && std::abs (second->staleSpeed[0] - 130.0 / 120.0) < 1.0e-9);
    // again (the drag goes on): still kept, the speed from the length it was rendered for (120 BPM's)
    auto fasterStill = faster;
    clipops::followTempo (fasterStill, 140.0);
    const auto third = RackState::build (fasterStill, second.get(), 48000.0, f);
    CHECK (renders == 1 && third->instruments[0] == first->instruments[0] && third->stale (0));
    CHECK (std::abs (third->staleSpeed[0] - 140.0 / 120.0) < 1.0e-9 && std::abs (third->playedStretchSeconds[0] - 3.0) < 1.0e-9);
    // an unrelated edit while it renders: still kept (the same tempo, but its stretch is the old one)
    auto renamed = fasterStill;
    renamed.channels[0].name = "renamed";
    const auto fourth = RackState::build (renamed, third.get(), 48000.0, f);
    CHECK (renders == 1 && fourth->instruments[0] == first->instruments[0] && fourth->stale (0));
    // the render is ready: built anew from it, not stale
    ready = true;
    const auto fifth = RackState::build (renamed, fourth.get(), 48000.0, f);
    CHECK (renders == 2 && fifth->instruments[0] != first->instruments[0] && ! fifth->stale (0));
    // and the next edit keeps that one without asking
    const auto askedBefore = asked;
    const auto sixth = RackState::build (renamed, fifth.get(), 48000.0, f);
    CHECK (sixth->instruments[0] == fifth->instruments[0] && asked == askedBefore && renders == 2);
    // without the hook (an export): built anew at once
    ready = false;
    auto slower = renamed;
    clipops::followTempo (slower, 100.0);
    auto noHook = f;
    noHook.deferStretch = nullptr;
    const auto exported = RackState::build (slower, sixth.get(), 48000.0, noHook);
    CHECK (renders == 3 && exported->instruments[0] != sixth->instruments[0] && ! exported->stale (0));
    // a change beyond the stretch (another file) never waits
    auto other = renamed;
    other.channels[0].samplePath = "/stretch190un/other.wav";
    const auto otherFile = RackState::build (other, sixth.get(), 48000.0, f);
    CHECK (otherFile->instruments[0] != sixth->instruments[0] && ! otherFile->stale (0) && renders == 4);
    // Auto-warp on a clip that did not keep its pitch (its file at its own speed, 3 s): kept while its first stretch renders,
    // at the speed that fits the file's 3 s into the length it has now
    {
        auto plain = song;
        plain.channels[0].sampler.keepPitch = false;
        plain.channels[0].sampler.stretchBeats = 0.0f;
        plain.channels[0].sampler.warp.clear();
        ready = false;
        const auto p1 = RackState::build (plain, nullptr, 48000.0, f);
        auto warpedSong = plain;
        warpedSong.channels[0].sampler = song.channels[0].sampler; // (keep pitch, 6 beats = 3 s at 120 BPM)
        warpedSong.channels[0].sampler.stretchBeats = 8.0f;        // (4 s at 120 BPM)
        const auto rendersBefore = renders;
        const auto p2 = RackState::build (warpedSong, p1.get(), 48000.0, f);
        CHECK (p2->instruments[0] == p1->instruments[0] && p2->stale (0) && renders == rendersBefore);
        CHECK (p2->staleSpeed.size() == 1 && std::abs (p2->staleSpeed[0] - 3.0 / 4.0) < 1.0e-6);
        ready = true;
        const auto p3 = RackState::build (warpedSong, p2.get(), 48000.0, f);
        CHECK (p3->instruments[0] != p1->instruments[0] && ! p3->stale (0) && renders == rendersBefore + 1);
        CHECK (p3->restretched.size() == 1 && p3->restretched[0] == 1); // (its clips in progress start again in the new one)
    }
    // a channel that resamples (no keep pitch) never asks: the tempo only changes its speed
    auto resample = song;
    resample.channels[0].sampler.keepPitch = false;
    resample.channels[0].sampler.warp.clear();
    const auto r1 = RackState::build (resample, nullptr, 48000.0, f);
    auto resampleFaster = resample;
    clipops::followTempo (resampleFaster, 150.0);
    const auto askedNow = asked;
    const auto r2 = RackState::build (resampleFaster, r1.get(), 48000.0, f);
    CHECK (r2->instruments[0] == r1->instruments[0] && asked == askedNow && ! r2->stale (0));
}

// the key of a render follows everything the stretch depends on, and nothing else
TEST (stretch190un_request_key)
{
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = "/a.wav";
    c.sampler.keepPitch = true;
    c.sampler.stretchBeats = 8.0f;
    c.sampler.warp = { { 0.0, 0.0 }, { 4.0, 8.0 } };
    const auto base = stretchRequestKey (c, 120.0);
    CHECK (stretchRequestKey (c, 120.0) == base);
    CHECK (stretchRequestKey (c, 120.5) != base);
    auto d = c;
    d.name = "other name";
    d.volume = 0.3f;
    CHECK (stretchRequestKey (d, 120.0) == base);
    d = c;
    d.sampler.warp[1].beats = 8.5;
    CHECK (stretchRequestKey (d, 120.0) != base);
    d = c;
    d.sampler.stretchMethod = StretchMethod::beats;
    CHECK (stretchRequestKey (d, 120.0) != base);
    d = c;
    d.sampler.warpModes.tonesGrain = 50.0f;
    CHECK (stretchRequestKey (d, 120.0) != base);
    d = c;
    d.sampler.precompute.normalize = true;
    CHECK (stretchRequestKey (d, 120.0) != base);
    CHECK (stretchDeferrable (c, c));
    d = c;
    d.sampler.keepPitch = false;
    CHECK (! stretchDeferrable (c, d)); // (keep pitch turned off: nothing to render, built at once)
    CHECK (stretchDeferrable (d, c));   // (turned on — Auto-warp: its first stretch may render while the clip plays on)
    d.sampler.keepPitch = true;
    d.sampler.stretchBeats = 0.0f;
    CHECK (! stretchDeferrable (d, c)); // (kept its pitch with no Time: not this path)
    d = c;
    d.samplePath = "/b.wav";
    CHECK (! stretchDeferrable (c, d));
}
