// Round 192a (JUCE fix 641, cmake/LynxPatchJuce.cmake): one message at a time on a JUCE pipe. A plugin in a process of its own
// talks to LYNX over ChildProcessCoordinator / ChildProcessWorker, which ping each other every second from a thread of their
// own; a message larger than the pipe's buffer goes out in pieces, and the ping landed between two of them. Here two threads
// write to one end while the reader holds the large message half read, so the overlap is there every time.

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdio>
#include <functional>
#include <thread>
#include <vector>

namespace
{
int failures = 0;
void check (bool ok, const char* what, const juce::String& detail = {})
{
    std::printf ("%s %s%s\n", ok ? "ok  " : "FAIL", what, detail.isEmpty() ? "" : ("  [" + detail + "]").toRawUTF8());
    std::fflush (stdout);
    failures += ok ? 0 : 1;
}

constexpr juce::uint32 magic = 0x192a0641;
struct Header { juce::uint32 magic, seq, size; };

juce::MemoryBlock message (juce::uint32 seq, juce::uint32 size)
{
    juce::MemoryBlock b (sizeof (Header) + size);
    const Header h { magic, seq, size };
    b.copyFrom (&h, 0, sizeof (h));
    auto* p = static_cast<juce::uint8*> (b.getData()) + sizeof (h);
    for (juce::uint32 i = 0; i < size; ++i)
        p[i] = (juce::uint8) ('A' + (i * 7 + (i >> 8) + seq) % 53);
    return b;
}

struct Pipe
{
    juce::NamedPipe a, b; // the two ends, as LYNX and the plugin's process
    bool open()
    {
        static std::atomic<int> count { 0 };
        const auto name = "lynx192a" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()) + juce::String (++count);
        return a.createNewPipe (name) && b.openExisting (name);
    }
};

bool readAll (juce::NamedPipe& pipe, void* to, int bytes)
{
    for (auto* p = static_cast<char*> (to); bytes > 0;)
    {
        const auto got = pipe.read (p, bytes, 10000);
        if (got <= 0)
            return false;
        p += got;
        bytes -= got;
    }
    return true;
}

// One message; `started` is called once its first piece is read. `overMs`: read evenly over this time, by the clock (a sleep
// that takes too long is made up for). False: something else was in its place.
bool readMessage (juce::NamedPipe& pipe, juce::uint32& size, int overMs = 0, const std::function<void()>& started = {})
{
    Header h {};
    if (! readAll (pipe, &h, (int) sizeof (h)) || h.magic != magic || h.size > 100000000)
        return false;
    size = h.size;
    std::vector<juce::uint8> piece (16384);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (juce::uint32 at = 0; at < h.size;)
    {
        const auto n = juce::jmin ((juce::uint32) piece.size(), h.size - at);
        if (! readAll (pipe, piece.data(), (int) n))
            return false;
        for (juce::uint32 i = 0; i < n; ++i)
            if (piece[i] != (juce::uint8) ('A' + ((at + i) * 7 + ((at + i) >> 8) + h.seq) % 53))
                return false;
        if (at == 0 && started)
            started();
        at += n;
        if (const auto ahead = (int) (start + (double) overMs * at / h.size - juce::Time::getMillisecondCounterHiRes()); ahead > 0)
            juce::Thread::sleep (ahead);
    }
    return true;
}

// a large message with small ones from another thread meanwhile; all of them have the same time-out, as on one connection
void smallOnesDuringALargeOne (const char* what, juce::uint32 size, int overMs, int timeoutMs)
{
    Pipe pipe;
    if (! pipe.open())
        return check (false, what, "no pipe");
    juce::WaitableEvent halfRead { true };
    std::atomic<bool> largeOut { false }, smallOk { true };
    std::atomic<int> sent { 0 };
    std::thread large ([&] {
        const auto m = message (1, size);
        largeOut = pipe.a.write (m.getData(), (int) m.getSize(), timeoutMs) == (int) m.getSize();
    });
    std::thread small ([&] {
        halfRead.wait (10000);
        for (int i = 0; i < 40; ++i)
        {
            const auto m = message ((juce::uint32) (100 + i), 8);
            if (pipe.a.write (m.getData(), (int) m.getSize(), timeoutMs) != (int) m.getSize())
                smallOk = false;
            else
                ++sent;
            juce::Thread::sleep (1);
        }
    });
    auto whole = 0;
    juce::uint32 got = 0;
    auto intact = readMessage (pipe.b, got, overMs, [&] { halfRead.signal(); }) && got == size;
    const auto largeIntact = intact;
    while (intact && whole < 40)
    {
        intact = readMessage (pipe.b, got) && got == 8;
        whole += intact ? 1 : 0;
    }
    halfRead.signal();
    pipe.b.close(); // (a damaged stream: the writers see a closed pipe instead of waiting)
    if (! intact)
        pipe.a.close();
    large.join();
    small.join();
    check (intact && largeOut && smallOk, what,
           "the large one " + juce::String (largeIntact ? "arrived whole" : "arrived DAMAGED") + ", " + juce::String (whole) + " of 40 small ones read, " + juce::String (sent.load()) + " sent");
}

// both ends send large messages at the same time, each with a reader of its own (as InterprocessConnection has)
void bothWays()
{
    Pipe pipe;
    if (! pipe.open())
        return check (false, "both ends send large messages at once", "no pipe");
    std::atomic<int> whole { 0 };
    const auto start = juce::Time::getMillisecondCounter();
    std::vector<std::thread> threads;
    for (auto* end : { &pipe.a, &pipe.b })
    {
        threads.emplace_back ([end] {
            for (juce::uint32 i = 0; i < 5; ++i)
            {
                const auto m = message (i, 4000000);
                end->write (m.getData(), (int) m.getSize(), 10000);
            }
        });
        threads.emplace_back ([end, &whole] {
            juce::uint32 got = 0;
            for (int i = 0; i < 5 && readMessage (*end, got) && got == 4000000; ++i)
                ++whole;
        });
    }
    for (auto& t : threads)
        t.join();
    const auto ms = juce::Time::getMillisecondCounter() - start;
    check (whole == 10 && ms < 9000, "both ends send large messages at once and neither waits for the other", juce::String (whole.load()) + " of 10 whole, " + juce::String (ms) + " ms");
}

#if ! JUCE_WINDOWS
// A reader that stopped (a frozen plugin host): the pipe is full and the first writer holds the lock. Another one gives up
// after its own time-out, not after the first one's and then its own.
void readerStopped()
{
    constexpr int timeoutMs = 1500;
    Pipe pipe;
    if (! pipe.open())
        return check (false, "a reader that stopped", "no pipe");
    std::atomic<int> largeOut { 0 };
    const auto m = message (1, 4000000);
    std::thread large ([&] { largeOut = pipe.a.write (m.getData(), (int) m.getSize(), timeoutMs); });
    juce::Thread::sleep (100);
    const auto s = message (2, 8);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    const auto out = pipe.a.write (s.getData(), (int) s.getSize(), timeoutMs);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    large.join();
    // (with a time-out that starts anew after the lock it would be 1.9 of them; a loaded machine gets up to 1.7)
    check (largeOut < (int) m.getSize() && out < (int) s.getSize() && ms < 1.7 * timeoutMs, "a reader that stopped: a second writer gives up after its own time-out", juce::String (ms, 0) + " ms of " + juce::String (timeoutMs));

    // the reader goes on: half of the first message is in the pipe, so nothing may follow it (it would be read as the rest)
    std::vector<char> rest (65536);
    while (pipe.b.read (rest.data(), (int) rest.size(), 50) > 0)
    {
    }
    const auto after = pipe.a.write (s.getData(), (int) s.getSize(), timeoutMs);
    check (after < (int) s.getSize(), "after a message that did not go out whole nothing more is written to the pipe", juce::String (after) + " bytes");
}
#endif
} // namespace

int main()
{
    for (int i = 0; i < 3; ++i)
        smallOnesDuringALargeOne ("small messages sent during a large one do not land inside it", 6000000, 0, 10000);
   #if ! JUCE_WINDOWS
    // (as a ping behind a message that takes half of the time-out: it started later, so it still gets its turn)
    smallOnesDuringALargeOne ("small ones behind a large one that takes half of the time-out still go out", 2000000, 2500, 5000);
    readerStopped();
   #endif
    bothWays();
    std::printf ("%s\n", failures == 0 ? "All named pipe tests passed" : "Named pipe tests FAILED");
    return failures == 0 ? 0 : 1;
}
