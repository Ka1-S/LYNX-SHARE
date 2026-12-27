#pragma once

#include <juce_core/juce_core.h>

#include <memory>

namespace lynx
{
// Round 193c (core/FileReads.h): lets go of a thread that may be in a file read. It is told to stop and gets a moment; one that
// hangs on a drive that doesn't answer is neither killed nor waited for: its object stays with it. Its run() counts itself
// (filereads::Scope) and touches, after the read, only what it owns once it was told to stop.
template <class ThreadType>
void letGoOfReader (std::unique_ptr<ThreadType>& thread, int ms = 500)
{
    if (thread == nullptr)
        return;
    thread->signalThreadShouldExit();
    thread->notify();
    if (thread->waitForThreadToExit (ms))
        thread.reset();
    else
        (void) thread.release();
}
} // namespace lynx
