#pragma once

// macOS only, for the self-test's checks (round 192b). They run before the app's own message loop and turn the main run loop
// themselves. JUCE's messages come from a run loop source of order 1 (juce_MessageQueue_mac.h). The checks used to call
// CFRunLoopRunInMode (mode, 0, true): that pass ends after the FIRST waiting source that did something, lowest order first.
// While a system source of a lower order keeps waiting, JUCE's source never gets its turn, and timers and async answers stay
// queued for as long as the check waits. `false` serves every waiting source once per pass.
#include <memory>

#include <juce_events/juce_events.h>

#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>

namespace lynx::macpump
{
// one pass: every waiting source once (JUCE's delivers up to four messages), without waiting for new ones
inline void turn() { CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, false); }

// a message at the end of JUCE's queue: when it has arrived, everything posted before it has been delivered
struct Marker
{
    Marker() { juce::MessageManager::callAsync ([flag = arrived] { *flag = true; }); }
    bool delivered() const noexcept { return *arrived; }
    std::shared_ptr<bool> arrived = std::make_shared<bool> (false);
};

// what the pumps of this run saw: the self-test fails when a message did not arrive, or a check that waits to see that NOTHING
// happens would be green only because the message that could do it never came
struct Seen
{
    int calls = 0, missed = 0, slowestMs = 0;
};
inline Seen& seen()
{
    static Seen s;
    return s;
}

// delivers what is queued now (messages posted meanwhile come with the next call). The limit is only for a queue that is stuck.
inline bool oldPump() // (192b diag)
{
    static const bool old = juce::SystemStats::getEnvironmentVariable ("LYNX_OLDPUMP", {}).isNotEmpty();
    return old;
}
inline bool deliverQueued (int limitMs = 10000)
{
    if (oldPump())
    {
        for (int i = 0; i < 64 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
        return true;
    }
    const Marker end;
    const auto start = juce::Time::getMillisecondCounter();
    const auto passed = [start] { return (int) (juce::Time::getMillisecondCounter() - start); };
    do
        turn();
    while (! end.delivered() && passed() < limitMs);
    auto& s = seen();
    ++s.calls;
    s.slowestMs = juce::jmax (s.slowestMs, passed());
    s.missed += end.delivered() ? 0 : 1;
    return end.delivered();
}

// the fault made on purpose, for a check: does a message arrive while a source of a lower order than JUCE's always waits?
inline bool deliversBesideBusySource()
{
    struct Busy
    {
        CFRunLoopSourceRef source = nullptr;
        static void perform (void* info) { CFRunLoopSourceSignal (static_cast<Busy*> (info)->source); }
    } busy;
    CFRunLoopSourceContext context = {};
    context.info = &busy;
    context.perform = Busy::perform;
    busy.source = CFRunLoopSourceCreate (kCFAllocatorDefault, 0, &context);
    CFRunLoopAddSource (CFRunLoopGetMain(), busy.source, kCFRunLoopCommonModes);
    CFRunLoopSourceSignal (busy.source);
    const auto delivered = deliverQueued (5000);
    CFRunLoopRemoveSource (CFRunLoopGetMain(), busy.source, kCFRunLoopCommonModes);
    CFRunLoopSourceInvalidate (busy.source);
    CFRelease (busy.source);
    return delivered;
}
} // namespace lynx::macpump
#endif
