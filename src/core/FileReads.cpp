#include "core/FileReads.h"

#include <atomic>
#include <thread>
#include <vector>

#include "platform/CvWait.h"

namespace lynx::filereads
{
namespace
{
std::atomic<int> count { 0 };
std::atomic<bool> ends { false };
} // namespace

Scope::Scope() noexcept { ++count; } // (before the thread asks ending(): finish() counts it, or it does not start)
Scope::~Scope() { --count; }

bool ending() noexcept { return ends.load(); }
int reading() noexcept { return count.load(); }
void startAgainForTest() noexcept { ends = false; }

bool finish (int ms)
{
    ends = true;
    for (const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms); count > 0 && std::chrono::steady_clock::now() < end;)
        std::this_thread::sleep_for (std::chrono::milliseconds (5));
    return count == 0;
}

void keepIfReading (std::shared_ptr<void> used)
{
    static auto* kept = new std::vector<std::shared_ptr<void>>(); // (message thread; never freed: the process ends in a moment)
    if (ending() && reading() > 0)
        kept->push_back (std::move (used));
}

void Reader::start (std::function<void()> job, bool reads)
{
    (void) leave (patienceMs);
    auto s = std::make_shared<State>();
    auto scope = reads ? std::make_shared<Scope>() : nullptr; // (counted from here on, not once the thread runs: finish() would miss it)
    std::thread ([s, scope = std::move (scope), job = std::move (job)]() mutable {
        job();
        job = nullptr; // (what it holds goes before it counts as over)
        scope = nullptr;
        const std::scoped_lock l (s->lock);
        s->done = true;
        s->over.notify_all();
    }).detach();
    state = std::move (s);
}

bool Reader::running() const
{
    if (state == nullptr)
        return false;
    const std::scoped_lock l (state->lock);
    return ! state->done;
}

bool Reader::leave (int ms)
{
    const auto s = std::exchange (state, nullptr);
    if (s == nullptr)
        return true;
    std::unique_lock l (s->lock);
    return cvwait::waitFor (s->over, l, std::chrono::milliseconds (ms), [&] { return s->done; });
}
} // namespace lynx::filereads
