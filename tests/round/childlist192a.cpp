// Round 192a (JUCE fixes 667 and 668; built by tests/round/childlist192a.sh, with -fsanitize=thread): eight threads start 400
// processes through JUCE's manager, as LYNX's plugin loads do, while the message thread's timer goes through its list. All of them
// have to be collected. With LYNX's fixes also: a start of a process that never listens, given up after 300 ms, ends at once, and
// the process with it.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

namespace
{
int bad = 0;
void check (const char* what, bool ok, const juce::String& got) { std::printf ("%s %s: %s\n", ok ? "ok  " : "FAIL", what, got.toRawUTF8()); bad += ok ? 0 : 1; }

int zombies() // (this process's children that ended and were not collected)
{
    juce::ChildProcess ps;
    ps.start ("ps -o stat= --ppid " + juce::String ((int) getpid()));
    return juce::StringArray::fromLines (ps.readAllProcessOutput()).joinIntoString ({}).retainCharacters ("Z").length();
}

#if LYNX_GIVE_UP
struct Coordinator final : juce::ChildProcessCoordinator
{
    void handleMessageFromWorker (const juce::MemoryBlock&) override {}
};
#endif
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto* mm = juce::MessageManager::getInstance();
    std::atomic<int> started { 0 }, ended { 0 };
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back ([&] {
            for (int i = 0; i < 50; ++i)
            {
                if (juce::ChildProcessManager::getInstance()->createAndStartManagedChildProcess (juce::StringArray { "/bin/true" }, 0) != nullptr)
                    ++started;
                juce::Thread::sleep (80);
            }
            ++ended;
        });
    while (ended < 8)
        mm->runDispatchLoopUntil (10);
    for (auto& t : threads)
        t.join();
    for (int i = 0; i < 50 && juce::ChildProcessManager::getInstance()->hasRunningProcess(); ++i)
        mm->runDispatchLoopUntil (100);
    check ("every process was started", started == 400, juce::String (started.load()));
    const auto left = zombies();
    check ("every one is collected and the timer rests", left == 0 && ! juce::ChildProcessManager::getInstance()->hasRunningProcess(), juce::String (left) + " left");

   #if LYNX_GIVE_UP
    const auto deaf = juce::File::createTempFile (".sh");
    deaf.replaceWithText ("#!/bin/sh\nexec sleep 47\n");
    deaf.setExecutePermission (true);
    std::atomic<bool> giveUp { false }, done { false };
    double tookMs = 0.0;
    std::thread loader ([&] {
        juce::NamedPipe::lynxGiveUp() = &giveUp;
        Coordinator c;
        c.launchWorkerProcess (deaf, "lynx-check", -10000, 0);
        c.lynxAbandonWorkerProcess();
        juce::NamedPipe::lynxGiveUp() = nullptr;
        done = true;
    });
    mm->runDispatchLoopUntil (300);
    const auto early = done.load();
    const auto from = juce::Time::getMillisecondCounterHiRes();
    giveUp = true;
    while (! done)
        mm->runDispatchLoopUntil (5);
    tookMs = juce::Time::getMillisecondCounterHiRes() - from;
    loader.join();
    juce::ChildProcess pgrep;
    pgrep.start ("ps -o args= --ppid " + juce::String ((int) getpid()));
    const auto still = pgrep.readAllProcessOutput().contains ("sleep 47");
    check ("a start that is given up ends at once", ! early && tookMs < 500.0, juce::String (tookMs, 0) + " ms");
    check ("... and its process too", ! still, still ? "it runs" : "gone");
    deaf.deleteFile();
   #endif
    std::printf ("%d failed\n", bad);
    return bad == 0 ? 0 : 1;
}
