#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui
{
// Round 190wr (audit W2 X3): the smart tools' detection off the message thread. Tempo detection, Auto-warp, the slicers
// and the stem separation's preparation used to run on the message thread and froze the window for seconds per song.
// runSmartJob runs `work` on a low-priority worker behind a progress window with Cancel (as Convert to MIDI's job does):
// the window paints and answers while the detector runs; the window is modal, so the song cannot change under the job.
// `apply` runs afterwards on the message thread, only when the work finished and was not cancelled; it must look its
// target up again (the editor, the clip, the channel) and make its edit as one undo step, as the synchronous code did.
// A job that takes less than ~0.3 s never shows its window.
struct SmartJobContext
{
    std::function<bool()> cancelled;          // poll in long loops; true after Cancel or at shutdown
    std::function<void (double)> progress;    // 0..1, or -1 for "busy" (the default)
};

void runSmartJob (const juce::String& title, const juce::String& message, std::function<void (const SmartJobContext&)> work,
                  std::function<void()> apply);

// Off-screen checks and command-line routes: the jobs run on the calling thread (work, then apply) when this is set.
void setSmartJobsInline (bool inlineJobs) noexcept;
bool smartJobsInline() noexcept;

// How many jobs are running.
int runningSmartJobs() noexcept;

// App shutdown: every running job's work is told to stop and waited for; no `apply` runs.
void shutdownSmartJobs();
} // namespace lynx::ui
