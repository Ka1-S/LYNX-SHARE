// Round 192a: core/CloseWatch.h under ThreadSanitizer and AddressSanitizer. Built as `sleepcheck` by tests/round/closewatch192a.sh.
//   closewatch <rounds>          a call that comes back around the moment the watch copies: before it, during the copy and the
//                                writing, and after; the calling thread changes the project inside the call (as a plugin's request
//                                does), and changes and frees it right after the call. Every kept project must be the one at
//                                the call's beginning.
//   closewatch <rounds> live     the same with the live project in place of a snapshot: the sanitizer must complain (or the
//                                check itself), else this test finds nothing
#include "core/CloseWatch.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
using namespace lynx;

std::uint64_t mix (std::uint64_t h, std::uint64_t v) { return (h ^ v) * 1099511628211ull; }
std::uint64_t sumOf (const Song& s)
{
    auto h = mix (1469598103934665603ull, (std::uint64_t) (s.bpm * 1000.0));
    for (const auto& c : s.channels)
    {
        for (const char x : c.name)
            h = mix (h, (std::uint64_t) x);
        for (const char x : c.plugin.state)
            h = mix (h, (std::uint64_t) x);
        h = mix (h, (std::uint64_t) (c.volume * 1000.0f));
    }
    for (const auto& p : s.patterns)
        for (const auto& n : p.notes)
            h = mix (mix (h, (std::uint64_t) n.start), (std::uint64_t) n.key);
    return h;
}
void change (Song& s, int i)
{
    s.bpm = 60.0 + i % 200;
    auto& c = s.channels[(std::size_t) i % s.channels.size()];
    c.volume = (float) (i % 100) / 100.0f;
    c.name = "renamed " + std::to_string (i);
    c.plugin.state = std::string (512, (char) ('a' + i % 26));
    auto& notes = s.patterns[(std::size_t) i % s.patterns.size()].notes;
    notes[(std::size_t) i % notes.size()].key = i % 127;
    if (i % 7 == 0)
        notes.push_back (Note());
    if (i % 11 == 0 && s.channels.size() > 8)
        s.channels.erase (s.channels.begin());
}
Song project()
{
    Song s;
    for (int i = 0; i < 120; ++i)
    {
        ChannelDef c;
        c.name = "channel " + std::to_string (i);
        c.plugin.state = std::string (2000, (char) ('a' + i % 26));
        s.channels.push_back (c);
    }
    s.patterns.resize (20);
    for (auto& p : s.patterns)
        for (int i = 0; i < 200; ++i)
        {
            Note n;
            n.start = i * 24;
            n.key = i % 127;
            p.notes.push_back (n);
        }
    return s;
}
} // namespace

int main (int argc, char** argv)
{
    using clock = std::chrono::steady_clock;
    const auto rounds = argc > 1 ? std::atoi (argv[1]) : 300;
    const auto live = argc > 2 && std::strcmp (argv[2], "live") == 0;
    constexpr int afterMs = 5; // (LYNX's own is 3000: the same code)

    auto start = clock::now();
    const auto sample = project();
    { const auto copy = std::make_unique<const Song> (sample); std::printf ("project: %d channels, checksum %llx\n", (int) copy->channels.size(), (unsigned long long) sumOf (*copy)); }
    const auto copyUs = std::max<long long> (200, std::chrono::duration_cast<std::chrono::microseconds> (clock::now() - start).count() / 3);

    std::atomic<std::uint64_t> wanted { 0 };
    std::atomic<int> kept { 0 }, wrong { 0 }, undone { 0 };
    int in = 0, longestUs = 0;
    {
        CloseWatch watch (afterMs, [&] (const Song& s, const std::string&) -> std::function<void()> {
            ++kept;
            if (sumOf (s) != wanted.load())
                ++wrong;
            return [&undone] { ++undone; };
        });
        unsigned seed = 192;
        const auto next = [&seed] { return (seed = seed * 1664525u + 1013904223u) >> 8; };
        for (int k = 0; k < rounds; ++k)
        {
            auto song = std::make_unique<Song> (sample);
            wanted = sumOf (*song);
            watch.begin (live ? std::shared_ptr<const Song> (song.get(), [] (const Song*) {}) : CloseWatch::snapshotOf (*song), "plug-in");
            // back between 1 ms before the watch wakes and three copies after it
            const auto back = clock::now() + std::chrono::microseconds (afterMs * 1000 - 1000 + (long long) (next() % (unsigned) (1000 + 3 * copyUs)));
            int i = (int) (next() % 1000);
            do
                change (*song, ++i); // inside the plugin's call
            while (clock::now() < back);
            const auto from = clock::now();
            watch.end();
            longestUs = std::max (longestUs, (int) std::chrono::duration_cast<std::chrono::microseconds> (clock::now() - from).count());
            change (*song, ++i); // LYNX goes on
            song.reset();        // ... with another project
            in += i > 0 ? 1 : 0;
        }
    }
    std::printf ("rounds %d, kept %d, taken back %d, not the project of the beginning %d, longest wait at the end %d us (a copy about %lld us)\n", in, kept.load(), undone.load(),
                 wrong.load(), longestUs, copyUs);
    // both sides of the moment must have come up
    const auto both = kept.load() > rounds / 20 && kept.load() < rounds;
    if (! both)
        std::printf ("the calls did not come back on both sides of the copy\n");
    return wrong.load() == 0 && kept.load() == undone.load() && both ? 0 : 1;
}
