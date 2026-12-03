#pragma once

// Round 190un (issue #381, chlantutztetr: "software freezes when adjusting the bpm of a project when a sample is warped").
// A channel stretched to the tempo keeping its pitch (Time set with a Stretch mode, warp markers) plays a copy of its
// sample rendered offline for the project's tempo (core/TimeStretch). Every tempo change built the channel again on the
// message thread, which rendered the whole stretch there: a 3:53 song with 119 auto-warp markers took seconds per step,
// and a drag of the tempo display asked for one per pixel, so LYNX stopped responding.
//
// Now the live engine (engine/AudioEngine) keeps the channel's running instrument while the stretch for the new settings
// renders on a worker thread, and builds the channel again once it is ready. Until then the kept copy plays at the new
// tempo: its sampler reads the old stretch at the new length (SamplerInstrument::baseRate from its Time and the tempo), as
// FL plays a precomputed stretch (REA_rodada3 §5.1: r = len / (T·mul) over the buffer already stretched) until its
// restretch. Exports and other offline renders keep rendering the stretch in place (bit for bit as before).
//
// This file is the queue's logic, without threads or clocks of its own, so the tests can drive it step by step:
//  - one wanted render per channel: a newer request for the channel replaces the waiting one, and cancels the one
//    rendering if it is for other settings (its result is thrown away);
//  - debounce: a request runs only once its channel has asked for nothing else for `debounceMs` (a drag of the tempo
//    display asks for a new render at every step; only where it stops is rendered);
//  - a finished render is kept, by its key, until the next publish has built the channel from it.

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>


namespace lynx::stretchdefer
{
// Whether the live engine defers stretch renders (default on). Off: every build renders in place, as before round 190un
// (the tests' A/B).
bool enabled() noexcept;
void setEnabled (bool on) noexcept;
// Whether a channel built anew from its new stretch while its clips play starts them again where they are (default on;
// RackState::restretched). Off: they go silent until they start again, as before round 190un (the tests' A/B).
bool resumeEnabled() noexcept;
void setResumeEnabled (bool on) noexcept;

// What a render returns: what it made, held until the channel is built from it (the stretched copies stay in their caches
// while they are held); nullptr = nothing (cancelled, failed: the channel is built in place then, as before).
using Result = std::shared_ptr<const void>;
// A render; `cancelled` turns true when a newer request made it useless (it may stop early and return anything).
using Render = std::function<Result (const std::atomic<bool>& cancelled)>;

class Queue
{
public:
    explicit Queue (double debounceMs = 150.0) : debounce (debounceMs) {}

    enum class Answer
    {
        ready,   // the render for `key` is done: build the channel now (it reads the stretch from the cache)
        deferred // keep the channel's running instrument; the render is waiting or running
    };
    // A build wants channel `channel`'s stretch `key` (message thread), at time `nowMs`.
    Answer request (std::uint64_t channel, const std::string& key, Render render, double nowMs);

    struct Job
    {
        std::uint64_t channel = 0;
        std::string key;
        Render render;
        std::shared_ptr<std::atomic<bool>> cancelled;
    };
    // The next render due at `nowMs` (its channel asked for nothing else for the debounce time), marked running; empty
    // when none is due (dueInMs: how long until the next one is, or −1 when nothing waits). One render runs at a time.
    std::optional<Job> next (double nowMs, double* dueInMs = nullptr);
    // A render ended. True when its result was kept (the engine then builds the rack again).
    bool finished (const Job& job, Result result);

    // After a publish: the results it built from are let go; the ones it did not ask for (a channel removed, other
    // settings since) too. Results that finished after `publishStarted` (a serial from beginPublish) stay for the next.
    std::uint64_t beginPublish() noexcept { return ++publishSerial; }
    void endPublish (std::uint64_t publishStarted);

    void clear(); // everything waiting dropped, the running render cancelled, results let go (a new project, shutdown)

    bool idle() const noexcept { return waiting.empty() && ! running.has_value(); }
    bool hasResults() const noexcept { return ! done.empty(); }
    std::size_t waitingCount() const noexcept { return waiting.size(); }
    bool isRunning() const noexcept { return running.has_value(); }

    struct Counts
    {
        int requested = 0, started = 0, cancelled = 0, kept = 0, readyHits = 0;
    };
    const Counts& counts() const noexcept { return stats; }

private:
    struct Waiting
    {
        std::string key;
        Render render;
        double since = 0.0;
    };
    struct Running
    {
        std::uint64_t channel = 0;
        std::string key;
        std::shared_ptr<std::atomic<bool>> cancelled;
    };
    struct Done
    {
        std::uint64_t channel = 0;
        Result result;
        std::uint64_t serial = 0; // publishSerial when it finished
    };
    double debounce;
    std::map<std::uint64_t, Waiting> waiting; // by channel
    std::optional<Running> running;
    std::map<std::string, Done> done; // by key
    std::uint64_t publishSerial = 0;
    Counts stats;
};
} // namespace lynx::stretchdefer
