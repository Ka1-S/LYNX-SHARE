#pragma once

#include <juce_core/juce_core.h>
#include <deque>
#include <functional>
#include <memory>
#include <thread>

namespace lynx
{
class AudioEngine;

/// Renders the whole song to a new 24-bit / 44.1 kHz WAV file for remote control, one job at a time.
///
/// dispatch() runs on the message thread, after RemoteControl authenticated the caller (and, for render.start,
/// checked the project guards). render.start captures the song's live state, builds the export job on the message
/// thread and returns while a worker renders into a hidden sibling temporary; only a completed, non-cancelled render
/// is published, and never over an existing file. One render runs at a time for the whole process, so a listener that
/// is disabled and re-created cannot start a second one while a cancelled render winds down, and a job that has begun
/// publishing always completes.
///
/// The destructor runs on the message thread. It cancels a running job and joins its worker once the worker no longer
/// needs the message thread; otherwise it lets the worker finish on its own state (never this object or the live
/// engine) and detaches. The export job's engine and plugins are deleted on the message thread, by a posted call when
/// the last reference is dropped elsewhere, and left to process exit when no message loop can run that call.
class RemoteRenderControl final
{
public:
    explicit RemoteRenderControl (AudioEngine& engine);
    ~RemoteRenderControl();
    RemoteRenderControl (const RemoteRenderControl&) = delete;
    RemoteRenderControl& operator= (const RemoteRenderControl&) = delete;

    /// Handles render.start {path}, render.status {jobId} and render.cancel {jobId}. Returns the job's status:
    /// jobId, state (running, completed, cancelled or failed), progress (0..1), path, sourceProjectId, sourceRevision,
    /// cancelRequested, and error when the job failed. Throws RemoteError for a refused or unknown request.
    juce::var dispatch (const juce::String& op, const juce::var& args, const std::function<bool()>& cancelled);

private:
    struct Job;
    juce::var start (const juce::var& args, const std::function<bool()>& cancelled);
    std::shared_ptr<Job> find (const juce::var& args) const;
    juce::var status (Job& job) const;

    AudioEngine& engine;
    std::deque<std::shared_ptr<Job>> jobs; // oldest first, bounded; only the last one can still be running
    std::thread worker;                    // renders jobs.back()
};
} // namespace lynx
