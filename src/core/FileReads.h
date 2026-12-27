#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>

namespace lynx::filereads
{
// Round 193c: threads that may be in a file read. On a drive that was unplugged, or a network drive that is gone, a read can
// take a minute or never come back. Killing such a thread crashed LYNX after everything was saved ("exception not
// rethrown"), waiting for it kept LYNX from ever ending. So there is one rule for all of them: never killed, never waited for
// without a limit. They count themselves here (Scope); when LYNX ends it saves and closes everything as always, leaves alone
// what a thread still reading uses (keepIfReading, AudioEngine::shutDown) and then ends the process at once
// (crashguard::exitNow in Main.cpp's shutdown), before anything such a thread could wake up into is gone.

// While one exists its thread may be in a file read
class Scope
{
public:
    Scope() noexcept;
    ~Scope();
    Scope (const Scope&) = delete;
    Scope& operator= (const Scope&) = delete;
};

// LYNX ends: from now on reads don't start (they ask ending()). Waits up to `ms` for those under way; false: some still are
bool finish (int ms);
bool ending() noexcept;
int reading() noexcept;
void startAgainForTest() noexcept;

// What a reading thread uses, when its last owner lets it go while LYNX ends: kept as long as the process if one still reads
void keepIfReading (std::shared_ptr<void> used);

// A thread for a job that may be in a file read. The job owns, or shares, all it touches, or that is kept as above
class Reader
{
public:
    Reader() = default;
    ~Reader() { (void) leave (patienceMs); }
    Reader (const Reader&) = delete;
    Reader& operator= (const Reader&) = delete;

    // `reads`: all of the job counts as a read; false: it counts its reads itself. (An earlier job is left first)
    void start (std::function<void()> job, bool reads = true);
    bool running() const;
    // Waits up to `ms` for the job, then goes on without it. True: it was over
    bool leave (int ms);

    static constexpr int patienceMs = 500;

private:
    struct State
    {
        std::mutex lock;
        std::condition_variable over;
        bool done = false;
    };
    std::shared_ptr<State> state;
};
} // namespace lynx::filereads
