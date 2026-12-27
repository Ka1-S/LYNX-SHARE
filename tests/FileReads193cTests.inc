// Round 193c (core/FileReads.h): a thread in a read that never comes back is left behind, never killed or waited for
#include "core/FileReads.h"

#include <atomic>
#include <chrono>
#include <future>

TEST (file_reads_reader_left_behind_193c)
{
    using namespace lynx;
    using Clock = std::chrono::steady_clock;
    const auto ms = [] (Clock::time_point since) { return (int) std::chrono::duration_cast<std::chrono::milliseconds> (Clock::now() - since).count(); };
    CHECK (filereads::reading() == 0 && ! filereads::ending());

    std::promise<void> drive; // (answers when it is told to)
    const auto answer = drive.get_future().share();
    const auto used = std::make_shared<std::atomic<int>> (0);
    {
        filereads::Reader r;
        CHECK (r.leave (0) && ! r.running()); // (nothing to leave)
        r.start ([answer, used] { answer.wait(); ++*used; });
        CHECK (r.running() && filereads::reading() == 1);
        const auto began = Clock::now();
        CHECK (! r.leave (50));
        CHECK (ms (began) >= 45 && ms (began) < 2000);
        CHECK (! r.running()); // (this Reader is free for another job)
        std::atomic<bool> second { false };
        r.start ([&second] { second = true; });
        CHECK (r.leave (5000) && second);
    }
    CHECK (*used == 0 && used.use_count() == 2); // (what the job shares is still there)

    // LYNX ends: the hanging one is reported within the limit, and what it uses is kept
    const auto began = Clock::now();
    CHECK (! filereads::finish (50));
    CHECK (filereads::ending() && ms (began) < 2000);
    auto owner = std::make_shared<int> (1);
    const std::weak_ptr<int> kept = owner;
    filereads::keepIfReading (owner);
    owner.reset();
    CHECK (! kept.expired());

    drive.set_value();
    CHECK (filereads::finish (5000) && *used == 1);
    auto other = std::make_shared<int> (2);
    const std::weak_ptr<int> gone = other;
    filereads::keepIfReading (other); // (nobody reads any more)
    other.reset();
    CHECK (gone.expired());
    filereads::startAgainForTest();
}
