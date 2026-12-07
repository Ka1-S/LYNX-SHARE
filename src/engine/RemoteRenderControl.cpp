#include "engine/RemoteRenderControl.h"

#include "engine/AudioEngine.h"
#include "engine/Exporter.h"
#include "engine/RemoteError.h"
#include "engine/RemoteFileSecurity.h"

#include <juce_events/juce_events.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace lynx
{
namespace
{
// One render at a time plus a bounded list of finished ones: a client keeps polling the job it started, and the list
// does not grow with the number of requests.
constexpr std::size_t maxJobs = 8;

// The temporary is a sibling of the destination with a suffix, so a destination name near the platform's limit leaves
// no room for one.
constexpr int maxTemporaryName = 200;

// Held for as long as any control's render runs: a listener that is disabled and re-created must not start a second
// render while a cancelled one is still winding down.
std::atomic<bool>& rendering()
{
    static std::atomic<bool> active { false };
    return active;
}

using Field = std::pair<const char*, juce::var>;

juce::var object (std::initializer_list<Field> fields)
{
    auto* value = new juce::DynamicObject();
    for (const auto& [key, item] : fields)
        value->setProperty (key, item);
    return value;
}

juce::String text (const std::string& value) { return juce::String::fromUTF8 (value.c_str()); }

void rejectUnknown (const juce::var& args, std::initializer_list<const char*> allowed)
{
    const auto* value = args.getDynamicObject();
    if (value == nullptr)
        throw RemoteError ("invalid", "Render arguments must be an object");
    for (const auto& field : value->getProperties())
        if (std::none_of (allowed.begin(), allowed.end(), [&] (const char* key) { return field.name.toString() == key; }))
            throw RemoteError ("invalid", "Unknown render argument: " + field.name.toString().toStdString());
}

// An export job's plugins may only be deleted on the message thread. The last reference can be dropped by the render's
// thread (a listener destroyed while a cancelled render winds down), so the deletion is posted there; a message loop
// that is already gone cannot run it, and deleting the plugins on the render's thread would be worse than leaving them
// to process exit.
struct DeleteOnMessageThread
{
    void operator() (ExportJob* job) const
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            delete job;
            return;
        }
        if (juce::MessageManager::callAsync ([job] { delete job; }))
            return;
        new ExportJob* (job); // (leaked on purpose: the process is exiting)
    }
};
} // namespace

struct RemoteRenderControl::Job
{
    enum class Stage
    {
        running,
        publishing, // the render finished and the output is being published: a cancel no longer applies
        completed,
        cancelled,
        failed
    };

    juce::String id, projectId;
    std::uint64_t revision = 0;
    juce::File destination, temporary;
    std::shared_ptr<ExportJob> exporter; // built on the message thread; its deleter keeps the plugins there
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> cancelRequested { false }, exited { false };
    std::mutex lock;
    Stage stage = Stage::running; // guarded by lock
    juce::String error;           // guarded by lock; set when the job failed
};

RemoteRenderControl::RemoteRenderControl (AudioEngine& e) : engine (e) {}

RemoteRenderControl::~RemoteRenderControl()
{
    if (! worker.joinable())
        return;

    auto exited = true;
    if (! jobs.empty())
    {
        auto& last = *jobs.back();
        const std::lock_guard<std::mutex> lock (last.lock);
        exited = last.exited.load();
        // A job that has begun publishing is left to complete: its output is already the caller's file.
        if (last.stage == Job::Stage::running)
            last.cancelRequested.store (true);
    }

    if (exited)
    {
        worker.join();
        return;
    }

    // The worker waits for the message thread inside the render (the graph handshake, ARA analysis), so joining it
    // from the message thread here would hang. It owns only the job above, never this object or the live engine.
    worker.detach();
}

juce::var RemoteRenderControl::dispatch (const juce::String& op, const juce::var& args,
                                         const std::function<bool()>& cancelled)
{
    jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());

    if (op == "render.start")
        return start (args, cancelled);

    if (op == "render.status" || op == "render.cancel")
    {
        rejectUnknown (args, { "jobId" });
        auto job = find (args);
        if (op == "render.cancel")
        {
            const std::lock_guard<std::mutex> lock (job->lock);
            if (job->stage == Job::Stage::running)
                job->cancelRequested.store (true);
        }
        return status (*job);
    }

    throw RemoteError ("invalid", "Unsupported render operation: " + op.toStdString());
}

juce::var RemoteRenderControl::start (const juce::var& args, const std::function<bool()>& cancelled)
{
    rejectUnknown (args, { "path", "expectedProjectId", "expectedEpoch", "expectedRevision" });

    if (rendering().exchange (true))
        throw RemoteError ("busy", "A render is running; wait for it to finish or cancel it");

    // Releases the slot unless the worker took it over; every way out before the worker starts must free it.
    struct Slot
    {
        ~Slot() { if (held) rendering().store (false); }
        bool held = true;
    } slot;

    if (LiveExportHold::current() != nullptr)
        throw RemoteError ("busy", "The Export window is rendering with the live engine's plugins; finish that export first");

    if (cancelled && cancelled())
        throw RemoteError ("invalid", "Render start cancelled before it began");

    const auto destination = remote_files::checkedProjectPath (args["path"], ".wav", true);
    const auto stem = destination.getFileNameWithoutExtension();
    const auto name = "." + stem + ".render-" + remote_files::randomToken().substring (0, 16) + ".wav";
    if (name.length() > maxTemporaryName)
        throw RemoteError ("invalid", "The destination's name leaves no room for a render's temporary file; use a shorter one");
    const auto temporary = remote_files::checkedProjectPath (
        juce::var (destination.getSiblingFile (name).getFullPathName()), ".wav", true);

    // The guards describe the song this render plays, so the device state is captured before the graph is built.
    auto song = engine.snapshotForRemoteControl();
    const auto projectId = text (engine.getSong().projectId);
    const auto revision = engine.getSongStamp();

    if (cancelled && cancelled())
        throw RemoteError ("invalid", "Render start cancelled before it began");

    std::shared_ptr<ExportJob> exporter (new ExportJob (song, ExportSettings{}.toOptions(), temporary),
                                        DeleteOnMessageThread {});

    if (cancelled && cancelled())
        throw RemoteError ("invalid", "Render start cancelled before it began");

    // The previous render finished above, so its worker no longer needs the message thread.
    if (worker.joinable())
        worker.join();

    auto job = std::make_shared<Job>();
    job->id = remote_files::randomToken();
    job->projectId = projectId;
    job->revision = revision;
    job->destination = destination;
    job->temporary = temporary;
    job->exporter = std::move (exporter);

    jobs.push_back (job);
    while (jobs.size() > maxJobs)
        jobs.pop_front();

    const auto work = [job] {
        juce::String error;
        auto rendered = false;
        try
        {
            rendered = job->exporter->run ([job] (double value) {
                job->progress.store (juce::jlimit (0.0, 1.0, value));
                return ! job->cancelRequested.load();
            }, error);
        }
        catch (...)
        {
            error = "The render could not run";
        }

        auto publish = false;
        {
            const std::lock_guard<std::mutex> lock (job->lock);
            if (job->cancelRequested.load())
            {
                job->stage = Job::Stage::cancelled;
            }
            else if (! rendered)
            {
                job->stage = Job::Stage::failed;
                job->error = error.isEmpty() ? "The render failed" : error;
            }
            else
            {
                job->stage = Job::Stage::publishing;
                publish = true;
            }
            // No terminal state before the cleanup: a cancelled or failed job exposes no file of its own.
            if (! publish)
                job->temporary.deleteFile();
        }

        if (publish)
        {
            auto published = false;
            juce::String publishError;
            try
            {
                remote_files::publishNewFile (job->temporary, job->destination);
                published = true;
            }
            catch (const std::exception& e)
            {
                publishError = juce::String::fromUTF8 (e.what());
            }
            catch (...)
            {
                publishError = "The rendered file could not be published";
            }

            job->temporary.deleteFile();
            const std::lock_guard<std::mutex> lock (job->lock);
            if (published)
            {
                job->progress.store (1.0);
                job->stage = Job::Stage::completed;
            }
            else
            {
                job->stage = Job::Stage::failed;
                job->error = publishError.isEmpty() ? "The rendered file could not be published" : publishError;
            }
        }

        job->exporter.reset(); // its deleter hands the engine to the message thread
        rendering().store (false);
        job->exited = true;
    };

    try
    {
        worker = std::thread (work);
    }
    catch (...)
    {
        jobs.pop_back(); // no phantom running job: the slot above was never handed over
        throw RemoteError ("failed", "The render could not start; no render is running");
    }

    slot.held = false;
    return status (*job);
}

std::shared_ptr<RemoteRenderControl::Job> RemoteRenderControl::find (const juce::var& args) const
{
    const auto& id = args["jobId"];
    if (! id.isString())
        throw RemoteError ("invalid", "jobId must be a string");

    for (const auto& job : jobs)
        if (job->id == id.toString())
            return job;

    throw RemoteError ("invalid", "Unknown jobId; start a render first");
}

juce::var RemoteRenderControl::status (Job& job) const
{
    const std::lock_guard<std::mutex> lock (job.lock);
    const auto state = job.stage == Job::Stage::running || job.stage == Job::Stage::publishing ? "running"
                     : job.stage == Job::Stage::completed                       ? "completed"
                     : job.stage == Job::Stage::cancelled                       ? "cancelled"
                                                                                : "failed";
    auto result = object ({ { "jobId", job.id },
                            { "state", state },
                            { "progress", job.stage == Job::Stage::completed ? 1.0 : job.progress.load() },
                            { "path", job.destination.getFullPathName() },
                            { "sourceProjectId", job.projectId },
                            { "sourceRevision", (juce::int64) job.revision },
                            { "cancelRequested", job.cancelRequested.load() } });
    if (job.stage == Job::Stage::failed && ! job.error.isEmpty())
        result.getDynamicObject()->setProperty ("error", job.error);
    return result;
}
} // namespace lynx
