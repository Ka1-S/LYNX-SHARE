#include "core/StretchDefer.h"

namespace lynx::stretchdefer
{
namespace
{
std::atomic<bool> on { true }, resume { true };
}

bool enabled() noexcept { return on.load (std::memory_order_relaxed); }
void setEnabled (bool yes) noexcept { on.store (yes, std::memory_order_relaxed); }
bool resumeEnabled() noexcept { return resume.load (std::memory_order_relaxed); }
void setResumeEnabled (bool yes) noexcept { resume.store (yes, std::memory_order_relaxed); }

Queue::Answer Queue::request (std::uint64_t channel, const std::string& key, Render render, double nowMs)
{
    ++stats.requested;
    if (done.count (key) > 0)
    {
        ++stats.readyHits;
        return Answer::ready;
    }
    // the channel's other results are out of date now (a newer tempo, other markers)
    for (auto it = done.begin(); it != done.end();)
        it = it->second.channel == channel ? done.erase (it) : std::next (it);
    if (running && running->channel == channel)
    {
        if (running->key == key)
        {
            waiting.erase (channel); // (it renders what is wanted: nothing else waits)
            return Answer::deferred;
        }
        running->cancelled->store (true, std::memory_order_relaxed); // superseded
    }
    auto& w = waiting[channel];
    if (w.key != key || ! w.render) // (the same request again — another edit's build — keeps its place in the debounce)
    {
        w.key = key;
        w.since = nowMs;
    }
    w.render = std::move (render);
    return Answer::deferred;
}

std::optional<Queue::Job> Queue::next (double nowMs, double* dueInMs)
{
    if (dueInMs != nullptr)
        *dueInMs = -1.0;
    if (running)
        return std::nullopt;
    auto best = waiting.end();
    for (auto it = waiting.begin(); it != waiting.end(); ++it)
        if (best == waiting.end() || it->second.since < best->second.since)
            best = it;
    if (best == waiting.end())
        return std::nullopt;
    const auto due = best->second.since + debounce;
    if (nowMs < due)
    {
        if (dueInMs != nullptr)
            *dueInMs = due - nowMs;
        return std::nullopt;
    }
    Job job { best->first, std::move (best->second.key), std::move (best->second.render), std::make_shared<std::atomic<bool>> (false) };
    waiting.erase (best);
    running = Running { job.channel, job.key, job.cancelled };
    ++stats.started;
    return job;
}

bool Queue::finished (const Job& job, Result result)
{
    if (running && running->cancelled == job.cancelled)
        running.reset();
    if (job.cancelled->load (std::memory_order_relaxed) || result == nullptr)
    {
        ++stats.cancelled;
        return false;
    }
    // (a newer request for the channel that waits makes this one stale too: it is kept anyway, the build decides)
    done[job.key] = Done { job.channel, std::move (result), publishSerial };
    ++stats.kept;
    return true;
}

void Queue::endPublish (std::uint64_t publishStarted)
{
    for (auto it = done.begin(); it != done.end();)
        it = it->second.serial < publishStarted ? done.erase (it) : std::next (it);
}

void Queue::clear()
{
    waiting.clear();
    if (running)
        running->cancelled->store (true, std::memory_order_relaxed);
    done.clear();
}
} // namespace lynx::stretchdefer
