// A VST3 effect with ARA 2 that behaves like a Windows ARA plugin behind a bridge on Linux (issue #556: "Edit in ARA"
// with Melodyne through yabridge froze LYNX). Everything the plugin does on its GUI runs on a thread of its own, as a
// bridged plugin's runs on Wine's GUI thread:
//   - notifyModelUpdates (the host calls it on its message thread) is handed to that thread and waited for;
//   - the editor's size changes come from that thread: the host's IRunLoop is asked to run IPlugFrame::resizeView on the
//     host's message thread, and the plugin's GUI thread waits until it has run.
// So a host that calls notifyModelUpdates while such a resize is on its way waits for ever: each side waits for the other.
// LYNX_TEST_ARA_MODE:
//   opening (default)  the editor changes its size six times in its first second, 150 ms of work before each
//   late               one size change 3 s after the editor opened, with no work before it
// Closing (round 192a, issue #556: LYNX froze while it closed the window of a Windows plugin): IPlugView::removed() also needs the
// plugin's GUI thread, so a request of that thread that still waits for the host's run loop then holds both for ever. The editor
// changes nothing by itself in these; a test in the same process asks with lynxTestAsk (below):
//   close              removed() waits for the GUI thread
//   close-onsize       the same, and each size the host sends is answered with a size change (asked by the GUI thread)
//   close-served       removed() itself asks the run loop for something and waits for it: only a host that serves it gets out
//   close-slow         removed() takes 6 s
// LYNX_TEST_ARA_LOG = a file path: one line per event ("attached", "update", "resize <k>", "removed").
// Audio passes through. Linux only (the host's run loop). Built against the VST3 SDK's pluginterfaces and ARA's sources:
//   V=<JUCE>/modules/juce_audio_processors/format_types/VST3_SDK
//   B="LYNX Test ARA.vst3/Contents/x86_64-linux"; mkdir -p "$B"
//   c++ -shared -fPIC -O2 -std=c++17 -I$V -Ithird_party/ara tools/testplugin/lynx_test_ara_vst3.cpp
//       third_party/ara/ARA_Library/Dispatch/ARAPlugInDispatch.cpp $V/pluginterfaces/base/funknown.cpp -lpthread
//       -o "$B/LYNX Test ARA.so"                                                                (one line)
//   LYNX --arawaittest "LYNX Test ARA.vst3" report.txt
#define INIT_CLASS_IID
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "ARA_API/ARAVST3.h"
#undef INIT_CLASS_IID
#include "ARA_Library/Dispatch/ARAPlugInDispatch.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>

#include <sys/socket.h>
#include <unistd.h>

#define LYNX_TEST_EXPORT __attribute__ ((visibility ("default")))

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace
{
constexpr const char* pluginName = "LYNX Test ARA";
const FUID effectUid (0x4C594E58, 0x41524131, 0x39326556, 0x53543301);
const FUID araFactoryUid (0x4C594E58, 0x41524131, 0x39326556, 0x53543302);

void logLine (const std::string& line)
{
    static std::mutex lock;
    static FILE* file = [] () -> FILE* {
        const char* path = std::getenv ("LYNX_TEST_ARA_LOG");
        return path != nullptr ? std::fopen (path, "a") : nullptr;
    }();
    const std::lock_guard<std::mutex> hold (lock);
    if (file != nullptr)
    {
        std::fprintf (file, "%s\n", line.c_str());
        std::fflush (file);
    }
}

bool modeIs (const char* wanted)
{
    const char* mode = std::getenv ("LYNX_TEST_ARA_MODE");
    return mode != nullptr && std::strcmp (mode, wanted) == 0;
}
bool lateMode() { return modeIs ("late"); }
bool closeMode() { return modeIs ("close") || modeIs ("close-onsize") || modeIs ("close-served") || modeIs ("close-slow"); }

// The plugin's GUI thread (Wine's, behind a bridge): one job after the other
class GuiThread
{
public:
    GuiThread() : thread ([this] { run(); }) {}
    ~GuiThread()
    {
        {
            const std::lock_guard<std::mutex> hold (lock);
            ending = true;
        }
        wake.notify_all();
        thread.join();
    }
    std::future<void> post (std::function<void()> job)
    {
        auto task = std::make_shared<std::packaged_task<void()>> (std::move (job));
        auto done = task->get_future();
        {
            const std::lock_guard<std::mutex> hold (lock);
            jobs.push_back ([task] { (*task)(); });
        }
        wake.notify_all();
        return done;
    }

private:
    void run()
    {
        for (;;)
        {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> hold (lock);
                wake.wait (hold, [this] { return ending || ! jobs.empty(); });
                if (jobs.empty())
                    return;
                job = std::move (jobs.front());
                jobs.pop_front();
            }
            job();
        }
    }
    std::mutex lock;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    bool ending = false;
    std::thread thread;
};

GuiThread& gui()
{
    static auto* thread = new GuiThread(); // (kept until the process ends)
    return *thread;
}

// The host's message thread, reached through its run loop: a socket it watches (as yabridge's RunLoopTasks)
class HostTasks final : public Linux::IEventHandler
{
public:
    explicit HostTasks (IPlugFrame* frame)
    {
        frame->queryInterface (Linux::IRunLoop::iid, (void**) &loop);
        if (loop != nullptr && ::socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0)
            loop->registerEventHandler (this, fds[0]);
    }
    ~HostTasks()
    {
        if (loop != nullptr)
        {
            loop->unregisterEventHandler (this);
            loop->release();
        }
        for (const auto fd : fds)
            if (fd >= 0)
                ::close (fd);
    }
    // runs `job` on the host's message thread and waits for it, however long that takes
    void runAndWait (std::function<void()> job)
    {
        auto task = std::make_shared<std::packaged_task<void()>> (std::move (job));
        auto done = task->get_future();
        {
            const std::lock_guard<std::mutex> hold (lock);
            tasks.push_back ([task] { (*task)(); });
        }
        const char x = 1;
        if (::write (fds[1], &x, 1) == 1)
        {
            ++asked;
            done.wait();
        }
    }
    // its socket stays readable whatever the host does (a plugin that always has something for it)
    void neverQuiet()
    {
        flooding = true;
        const char x = 1;
        std::ignore = ::write (fds[1], &x, 1);
    }
    // the next request it hands over ends in a fault of its own, once the one who asked has its answer
    std::atomic<bool> faultNext { false };
    std::atomic<int> asked { 0 };  // requests handed to the host's run loop so far
    std::atomic<int> served { 0 }; // calls of the host's run loop
    void PLUGIN_API onFDIsSet (Linux::FileDescriptor fd) override
    {
        ++served;
        if (flooding)
            return;
        char x = 0;
        if (::read (fd, &x, 1) != 1)
            return;
        std::function<void()> job;
        {
            const std::lock_guard<std::mutex> hold (lock);
            if (tasks.empty())
                return;
            job = std::move (tasks.front());
            tasks.pop_front();
        }
        job();
        if (faultNext.exchange (false))
        {
            volatile int* nowhere = nullptr;
            *nowhere = 1;
        }
    }
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, Linux::IEventHandler::iid))
        {
            *obj = static_cast<Linux::IEventHandler*> (this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }

private:
    std::atomic<bool> flooding { false };
    Linux::IRunLoop* loop = nullptr;
    int fds[2] { -1, -1 };
    std::mutex lock;
    std::deque<std::function<void()>> tasks;
};

// ---- the ARA side ------------------------------------------------------------------------------------------------------
using namespace ARA;

template <typename Ref>
Ref newRef()
{
    static std::atomic<std::uintptr_t> next { 1 };
    return reinterpret_cast<Ref> (next++ * 16);
}

const ARAFactory* araFactory();

class Document final : public PlugIn::DocumentControllerInterface
{
public:
    Document() : instance (this) {}
    const ARADocumentControllerInstance* get() const { return &instance; }

    void destroyDocumentController() noexcept override { delete this; }
    const ARAFactory* getFactory() const noexcept override { return araFactory(); }
    void beginEditing() noexcept override {}
    void endEditing() noexcept override {}
    // (the bridge: handed to the plugin's GUI thread, the host's message thread waits for the answer)
    void notifyModelUpdates() noexcept override
    {
        gui().post ([] { logLine ("update"); }).wait();
    }
    bool restoreObjectsFromArchive (ARAArchiveReaderHostRef, const ARARestoreObjectsFilter*) noexcept override { return true; }
    bool storeObjectsToArchive (ARAArchiveWriterHostRef, const ARAStoreObjectsFilter*) noexcept override { return true; }
    bool storeAudioSourceToAudioFileChunk (ARAArchiveWriterHostRef, ARAAudioSourceRef, ARAPersistentID*, bool*) noexcept override { return false; }
    void updateDocumentProperties (PlugIn::PropertiesPtr<ARADocumentProperties>) noexcept override {}
    ARAMusicalContextRef createMusicalContext (ARAMusicalContextHostRef, PlugIn::PropertiesPtr<ARAMusicalContextProperties>) noexcept override { return newRef<ARAMusicalContextRef>(); }
    void updateMusicalContextProperties (ARAMusicalContextRef, PlugIn::PropertiesPtr<ARAMusicalContextProperties>) noexcept override {}
    void updateMusicalContextContent (ARAMusicalContextRef, const ARAContentTimeRange*, ContentUpdateScopes) noexcept override {}
    void destroyMusicalContext (ARAMusicalContextRef) noexcept override {}
    ARARegionSequenceRef createRegionSequence (ARARegionSequenceHostRef, PlugIn::PropertiesPtr<ARARegionSequenceProperties>) noexcept override { return newRef<ARARegionSequenceRef>(); }
    void updateRegionSequenceProperties (ARARegionSequenceRef, PlugIn::PropertiesPtr<ARARegionSequenceProperties>) noexcept override {}
    void destroyRegionSequence (ARARegionSequenceRef) noexcept override {}
    ARAAudioSourceRef createAudioSource (ARAAudioSourceHostRef, PlugIn::PropertiesPtr<ARAAudioSourceProperties>) noexcept override { return newRef<ARAAudioSourceRef>(); }
    void updateAudioSourceProperties (ARAAudioSourceRef, PlugIn::PropertiesPtr<ARAAudioSourceProperties>) noexcept override {}
    void updateAudioSourceContent (ARAAudioSourceRef, const ARAContentTimeRange*, ContentUpdateScopes) noexcept override {}
    void enableAudioSourceSamplesAccess (ARAAudioSourceRef, bool) noexcept override {}
    void deactivateAudioSourceForUndoHistory (ARAAudioSourceRef, bool) noexcept override {}
    void destroyAudioSource (ARAAudioSourceRef) noexcept override {}
    ARAAudioModificationRef createAudioModification (ARAAudioSourceRef, ARAAudioModificationHostRef, PlugIn::PropertiesPtr<ARAAudioModificationProperties>) noexcept override { return newRef<ARAAudioModificationRef>(); }
    ARAAudioModificationRef cloneAudioModification (ARAAudioModificationRef, ARAAudioModificationHostRef, PlugIn::PropertiesPtr<ARAAudioModificationProperties>) noexcept override { return newRef<ARAAudioModificationRef>(); }
    void updateAudioModificationProperties (ARAAudioModificationRef, PlugIn::PropertiesPtr<ARAAudioModificationProperties>) noexcept override {}
    void deactivateAudioModificationForUndoHistory (ARAAudioModificationRef, bool) noexcept override {}
    void destroyAudioModification (ARAAudioModificationRef) noexcept override {}
    ARAPlaybackRegionRef createPlaybackRegion (ARAAudioModificationRef, ARAPlaybackRegionHostRef, PlugIn::PropertiesPtr<ARAPlaybackRegionProperties>) noexcept override { return newRef<ARAPlaybackRegionRef>(); }
    void updatePlaybackRegionProperties (ARAPlaybackRegionRef, PlugIn::PropertiesPtr<ARAPlaybackRegionProperties>) noexcept override {}
    void destroyPlaybackRegion (ARAPlaybackRegionRef) noexcept override {}
    void getPlaybackRegionHeadAndTailTime (ARAPlaybackRegionRef, ARATimeDuration* head, ARATimeDuration* tail) noexcept override { *head = *tail = 0.0; }
    bool isAudioSourceContentAvailable (ARAAudioSourceRef, ARAContentType) noexcept override { return false; }
    ARAContentGrade getAudioSourceContentGrade (ARAAudioSourceRef, ARAContentType) noexcept override { return kARAContentGradeInitial; }
    ARAContentReaderRef createAudioSourceContentReader (ARAAudioSourceRef, ARAContentType, const ARAContentTimeRange*) noexcept override { return nullptr; }
    bool isAudioModificationContentAvailable (ARAAudioModificationRef, ARAContentType) noexcept override { return false; }
    ARAContentGrade getAudioModificationContentGrade (ARAAudioModificationRef, ARAContentType) noexcept override { return kARAContentGradeInitial; }
    ARAContentReaderRef createAudioModificationContentReader (ARAAudioModificationRef, ARAContentType, const ARAContentTimeRange*) noexcept override { return nullptr; }
    bool isPlaybackRegionContentAvailable (ARAPlaybackRegionRef, ARAContentType) noexcept override { return false; }
    ARAContentGrade getPlaybackRegionContentGrade (ARAPlaybackRegionRef, ARAContentType) noexcept override { return kARAContentGradeInitial; }
    ARAContentReaderRef createPlaybackRegionContentReader (ARAPlaybackRegionRef, ARAContentType, const ARAContentTimeRange*) noexcept override { return nullptr; }
    ARAInt32 getContentReaderEventCount (ARAContentReaderRef) noexcept override { return 0; }
    const void* getContentReaderDataForEvent (ARAContentReaderRef, ARAInt32) noexcept override { return nullptr; }
    void destroyContentReader (ARAContentReaderRef) noexcept override {}
    bool isAudioSourceContentAnalysisIncomplete (ARAAudioSourceRef, ARAContentType) noexcept override { return false; }
    void requestAudioSourceContentAnalysis (ARAAudioSourceRef, ARASize, const ARAContentType[]) noexcept override {}
    ARAInt32 getProcessingAlgorithmsCount() noexcept override { return 0; }
    const ARAProcessingAlgorithmProperties* getProcessingAlgorithmProperties (ARAInt32) noexcept override { return nullptr; }
    ARAInt32 getProcessingAlgorithmForAudioSource (ARAAudioSourceRef) noexcept override { return 0; }
    void requestProcessingAlgorithmForAudioSource (ARAAudioSourceRef, ARAInt32) noexcept override {}
    bool isLicensedForCapabilities (bool, ARASize, const ARAContentType[], ARAPlaybackTransformationFlags) noexcept override { return true; }

private:
    PlugIn::DocumentControllerInstance instance;
};

void ARA_CALL initializeAra (const ARAInterfaceConfiguration*) {}
void ARA_CALL uninitializeAra() {}
const ARADocumentControllerInstance* ARA_CALL createDocument (const ARADocumentControllerHostInstance*, const ARADocumentProperties*)
{
    return (new Document())->get();
}

const ARAFactory* araFactory()
{
    static const ARAFactory factory = [] {
        ARAFactory f {};
        f.structSize = kARAFactoryMinSize;
        f.lowestSupportedApiGeneration = kARAAPIGeneration_2_0_Final;
        f.highestSupportedApiGeneration = kARAAPIGeneration_2_0_Final;
        f.factoryID = "com.lynx-share.testara.factory";
        f.initializeARAWithConfiguration = initializeAra;
        f.uninitializeARA = uninitializeAra;
        f.plugInName = pluginName;
        f.manufacturerName = "LYNX";
        f.informationURL = "https://github.com/Ka1-S/LYNX-SHARE";
        f.version = "1.0.0";
        f.createDocumentControllerWithDocument = createDocument;
        f.documentArchiveID = "com.lynx-share.testara.archive.1";
        f.supportedPlaybackTransformationFlags = kARAPlaybackTransformationNoChanges;
        return f;
    }();
    return &factory;
}

struct Renderers final : public PlugIn::PlaybackRendererInterface, public PlugIn::EditorRendererInterface, public PlugIn::EditorViewInterface
{
    void addPlaybackRegion (ARAPlaybackRegionRef) noexcept override {}
    void removePlaybackRegion (ARAPlaybackRegionRef) noexcept override {}
    void addRegionSequence (ARARegionSequenceRef) noexcept override {}
    void removeRegionSequence (ARARegionSequenceRef) noexcept override {}
    void notifySelection (SizedStructPtr<ARAViewSelection>) noexcept override {}
    void notifyHideRegionSequences (ARASize, const ARARegionSequenceRef[]) noexcept override {}
};

// ---- the editor --------------------------------------------------------------------------------------------------------
class View final : public IPlugView
{
public:
    ~View() { closed(); }
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IPlugView::iid))
        {
            addRef();
            *obj = static_cast<IPlugView*> (this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override
    {
        const auto r = --refs;
        if (r == 0)
            delete this;
        return r;
    }
    tresult PLUGIN_API isPlatformTypeSupported (FIDString type) override
    {
        return std::strcmp (type, kPlatformTypeX11EmbedWindowID) == 0 ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API attached (void*, FIDString) override
    {
        logLine ("attached");
        if (frame == nullptr)
            return kResultOk;
        alive = std::make_shared<std::atomic<bool>> (true);
        tasks = std::make_shared<HostTasks> (frame);
        if (closeMode())
        {
            shown = this;
            return kResultOk;
        }
        if (lateMode()) // (the plugin's own timer: its GUI thread answers calls until then)
            std::thread ([this, on = alive, host = tasks] {
                std::this_thread::sleep_for (std::chrono::seconds (3));
                gui().post ([this, on, host] { resize (1, on, host); });
            }).detach();
        else
            workAndResize (1, alive, tasks);
        return kResultOk;
    }
    tresult PLUGIN_API removed() override
    {
        logLine ("removed");
        shown = nullptr;
        if (closeMode())
        {
            const auto host = tasks;
            const auto served = modeIs ("close-served");
            gui().post ([host, served] {
                if (served && host != nullptr)
                    host->runAndWait ([] {});
                if (modeIs ("close-slow"))
                    std::this_thread::sleep_for (std::chrono::seconds (6));
            }).wait();
            if (host != nullptr)
                logLine ("served " + std::to_string (host->served.load()));
        }
        closed();
        logLine ("removed: done");
        return kResultOk;
    }
    tresult PLUGIN_API onWheel (float) override { return kResultFalse; }
    tresult PLUGIN_API onKeyDown (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API onKeyUp (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API getSize (ViewRect* r) override
    {
        *r = size;
        return kResultOk;
    }
    tresult PLUGIN_API onSize (ViewRect* r) override
    {
        size = *r;
        if (shown == this)
        {
            logLine ("size " + std::to_string (size.getWidth()) + "x" + std::to_string (size.getHeight()));
            if (modeIs ("close-onsize"))
                gui().post ([this, on = alive, host = tasks] { askSize (on, host); });
        }
        return kResultOk;
    }
    tresult PLUGIN_API onFocus (TBool) override { return kResultOk; }
    tresult PLUGIN_API setFrame (IPlugFrame* f) override
    {
        frame = f;
        return kResultOk;
    }
    tresult PLUGIN_API canResize() override { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint (ViewRect*) override { return kResultTrue; }

    // what the plugin's GUI thread asks of the host's message thread, handed to the run loop when this returns: "size" a size
    // change, "call" fn (ctx), "fault" the call crashes in the plugin's code, "never quiet" the run loop's socket stays readable
    bool ask (const char* what, void (*fn) (void*), void* ctx)
    {
        const auto host = tasks;
        if (host == nullptr)
            return false;
        if (std::strcmp (what, "never quiet") == 0)
        {
            host->neverQuiet();
            return true;
        }
        const auto before = host->asked.load();
        if (std::strcmp (what, "fault") == 0)
        {
            host->faultNext = true;
            gui().post ([host] { host->runAndWait ([] {}); });
        }
        else if (std::strcmp (what, "size") == 0)
            gui().post ([this, on = alive, host] { askSize (on, host); });
        else
            gui().post ([host, fn, ctx] { host->runAndWait ([fn, ctx] { fn (ctx); }); });
        for (int i = 0; i < 2000 && host->asked.load() == before; ++i)
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        return host->asked.load() != before;
    }
    static inline View* shown = nullptr; // (the host's message thread)

private:
    void askSize (const std::shared_ptr<std::atomic<bool>>& on, const std::shared_ptr<HostTasks>& host)
    {
        host->runAndWait ([this, on] {
            if (! *on)
                return;
            ViewRect r (0, 0, 440, 330);
            const auto answer = frame->resizeView (this, &r);
            logLine (std::string ("asked for a size: ") + (answer == kResultTrue ? "taken" : "refused"));
        });
    }
    // 150 ms of work on the GUI thread, a size change, then the next one (calls from the host come in between)
    void workAndResize (int k, std::shared_ptr<std::atomic<bool>> on, std::shared_ptr<HostTasks> host)
    {
        gui().post ([this, k, on, host] {
            std::this_thread::sleep_for (std::chrono::milliseconds (150));
            resize (k, on, host);
            if (k < 6 && *on)
                workAndResize (k + 1, on, host);
        });
    }
    void resize (int k, const std::shared_ptr<std::atomic<bool>>& on, const std::shared_ptr<HostTasks>& host)
    {
        if (! *on)
            return;
        host->runAndWait ([this, k, on] {
            if (! *on) // (both on the host's message thread: the view is still there)
                return;
            ViewRect r (0, 0, 400 + 20 * k, 300 + 10 * k);
            frame->resizeView (this, &r);
            logLine ("resize " + std::to_string (k));
        });
    }
    void closed()
    {
        if (alive != nullptr)
            *alive = false;
        tasks.reset();
    }
    std::atomic<uint32> refs { 1 };
    IPlugFrame* frame = nullptr;
    ViewRect size { 0, 0, 400, 300 };
    std::shared_ptr<std::atomic<bool>> alive;
    std::shared_ptr<HostTasks> tasks;
};

// ---- the effect ----------------------------------------------------------------------------------------------------------
class TestAra final : public IComponent, public IAudioProcessor, public IEditController, public IPlugInEntryPoint, public IPlugInEntryPoint2
{
public:
    TestAra() : extension (&renderers, &renderers, &renderers) {}
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        const auto give = [this, obj] (auto* face) {
            addRef();
            *obj = face;
            return kResultOk;
        };
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IPluginBase::iid)
            || FUnknownPrivate::iidEqual (iid, IComponent::iid))
            return give (static_cast<IComponent*> (this));
        if (FUnknownPrivate::iidEqual (iid, IAudioProcessor::iid))
            return give (static_cast<IAudioProcessor*> (this));
        if (FUnknownPrivate::iidEqual (iid, IEditController::iid))
            return give (static_cast<IEditController*> (this));
        if (FUnknownPrivate::iidEqual (iid, IPlugInEntryPoint::iid))
            return give (static_cast<IPlugInEntryPoint*> (this));
        if (FUnknownPrivate::iidEqual (iid, IPlugInEntryPoint2::iid))
            return give (static_cast<IPlugInEntryPoint2*> (this));
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override
    {
        const auto r = --refs;
        if (r == 0)
            delete this;
        return r;
    }
    tresult PLUGIN_API initialize (FUnknown*) override { return kResultOk; }
    tresult PLUGIN_API terminate() override { return kResultOk; }

    const ARAFactory* PLUGIN_API getFactory() override { return araFactory(); }
    const ARAPlugInExtensionInstance* PLUGIN_API bindToDocumentController (ARADocumentControllerRef) override { return &extension; }
    const ARAPlugInExtensionInstance* PLUGIN_API bindToDocumentControllerWithRoles (ARADocumentControllerRef, ARAPlugInInstanceRoleFlags,
                                                                                    ARAPlugInInstanceRoleFlags) override { return &extension; }

    tresult PLUGIN_API getControllerClassId (TUID) override { return kNotImplemented; } // single component
    tresult PLUGIN_API setIoMode (IoMode) override { return kResultOk; }
    int32 PLUGIN_API getBusCount (MediaType type, BusDirection) override { return type == kAudio ? 1 : 0; }
    tresult PLUGIN_API getBusInfo (MediaType type, BusDirection dir, int32 index, BusInfo& bus) override
    {
        if (type != kAudio || index != 0)
            return kInvalidArgument;
        std::memset (&bus, 0, sizeof (bus));
        bus.mediaType = type;
        bus.direction = dir;
        bus.channelCount = 2;
        bus.busType = kMain;
        bus.flags = BusInfo::kDefaultActive;
        bus.name[0] = dir == kOutput ? 'O' : 'I';
        return kResultOk;
    }
    tresult PLUGIN_API getRoutingInfo (RoutingInfo&, RoutingInfo&) override { return kNotImplemented; }
    tresult PLUGIN_API activateBus (MediaType, BusDirection, int32, TBool) override { return kResultOk; }
    tresult PLUGIN_API setActive (TBool) override { return kResultOk; }
    tresult PLUGIN_API setState (IBStream*) override { return kResultOk; }
    tresult PLUGIN_API getState (IBStream*) override { return kResultOk; }
    tresult PLUGIN_API setBusArrangements (SpeakerArrangement* ins, int32 numIns, SpeakerArrangement* outs, int32 numOuts) override
    {
        return numIns == 1 && numOuts == 1 && ins[0] == SpeakerArr::kStereo && outs[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API getBusArrangement (BusDirection, int32 index, SpeakerArrangement& arr) override
    {
        arr = SpeakerArr::kStereo;
        return index == 0 ? kResultOk : kInvalidArgument;
    }
    tresult PLUGIN_API canProcessSampleSize (int32 size) override { return size == kSample32 ? kResultTrue : kResultFalse; }
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    tresult PLUGIN_API setupProcessing (ProcessSetup&) override { return kResultOk; }
    tresult PLUGIN_API setProcessing (TBool) override { return kResultOk; }
    uint32 PLUGIN_API getTailSamples() override { return 0; }
    tresult PLUGIN_API process (ProcessData& data) override
    {
        if (data.numSamples > 0 && data.numInputs > 0 && data.numOutputs > 0 && data.inputs != nullptr && data.outputs != nullptr)
            for (int32 c = 0; c < 2 && c < data.inputs[0].numChannels && c < data.outputs[0].numChannels; ++c)
                if (const auto *in = data.inputs[0].channelBuffers32[c]; in != nullptr && data.outputs[0].channelBuffers32[c] != nullptr)
                    std::memmove (data.outputs[0].channelBuffers32[c], in, sizeof (float) * (std::size_t) data.numSamples);
        return kResultOk;
    }

    tresult PLUGIN_API setComponentState (IBStream*) override { return kResultOk; }
    int32 PLUGIN_API getParameterCount() override { return 0; }
    tresult PLUGIN_API getParameterInfo (int32, ParameterInfo&) override { return kInvalidArgument; }
    tresult PLUGIN_API getParamStringByValue (ParamID, ParamValue, String128) override { return kInvalidArgument; }
    tresult PLUGIN_API getParamValueByString (ParamID, TChar*, ParamValue&) override { return kInvalidArgument; }
    ParamValue PLUGIN_API normalizedParamToPlain (ParamID, ParamValue v) override { return v; }
    ParamValue PLUGIN_API plainParamToNormalized (ParamID, ParamValue v) override { return v; }
    ParamValue PLUGIN_API getParamNormalized (ParamID) override { return 0.0; }
    tresult PLUGIN_API setParamNormalized (ParamID, ParamValue) override { return kInvalidArgument; }
    tresult PLUGIN_API setComponentHandler (IComponentHandler*) override { return kResultOk; }
    IPlugView* PLUGIN_API createView (FIDString name) override
    {
        return std::strcmp (name, ViewType::kEditor) == 0 ? new View() : nullptr;
    }

private:
    std::atomic<uint32> refs { 1 };
    Renderers renderers;
    PlugIn::PlugInExtensionInstance extension;
};

class MainFactory final : public IMainFactory
{
public:
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IMainFactory::iid))
        {
            *obj = static_cast<IMainFactory*> (this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    const ARAFactory* PLUGIN_API getFactory() override { return araFactory(); }
};

class Factory final : public IPluginFactory2
{
public:
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IPluginFactory::iid)
            || FUnknownPrivate::iidEqual (iid, IPluginFactory2::iid))
        {
            *obj = static_cast<IPluginFactory2*> (this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API getFactoryInfo (PFactoryInfo* info) override
    {
        std::memset (static_cast<void*> (info), 0, sizeof (*info));
        std::strcpy (info->vendor, "LYNX");
        std::strcpy (info->url, "https://github.com/Ka1-S/LYNX-SHARE");
        info->flags = PFactoryInfo::kUnicode;
        return kResultOk;
    }
    int32 PLUGIN_API countClasses() override { return 2; }
    tresult PLUGIN_API getClassInfo (int32 index, PClassInfo* info) override
    {
        if (index < 0 || index > 1)
            return kInvalidArgument;
        std::memset (static_cast<void*> (info), 0, sizeof (*info));
        (index == 0 ? effectUid : araFactoryUid).toTUID (info->cid);
        info->cardinality = PClassInfo::kManyInstances;
        std::strcpy (info->category, index == 0 ? kVstAudioEffectClass : kARAMainFactoryClass);
        std::strcpy (info->name, pluginName);
        return kResultOk;
    }
    tresult PLUGIN_API getClassInfo2 (int32 index, PClassInfo2* info) override
    {
        PClassInfo basic;
        if (getClassInfo (index, &basic) != kResultOk)
            return kInvalidArgument;
        std::memset (static_cast<void*> (info), 0, sizeof (*info));
        std::memcpy (info->cid, basic.cid, sizeof (TUID));
        info->cardinality = basic.cardinality;
        std::strcpy (info->category, basic.category);
        std::strcpy (info->name, basic.name);
        std::strcpy (info->subCategories, index == 0 ? "Fx" : "");
        std::strcpy (info->vendor, "LYNX");
        std::strcpy (info->version, "1.0.0");
        std::strcpy (info->sdkVersion, "VST 3.7");
        return kResultOk;
    }
    tresult PLUGIN_API createInstance (FIDString cid, FIDString iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (cid, araFactoryUid.toTUID()))
        {
            static MainFactory main;
            return main.queryInterface (iid, obj);
        }
        if (! FUnknownPrivate::iidEqual (cid, effectUid.toTUID()))
        {
            *obj = nullptr;
            return kNoInterface;
        }
        auto* effect = new TestAra();
        const auto result = effect->queryInterface (iid, obj);
        effect->release();
        return result;
    }
};

Factory factory;
} // namespace

extern "C"
{
LYNX_TEST_EXPORT IPluginFactory* PLUGIN_API GetPluginFactory() { return static_cast<IPluginFactory2*> (&factory); }
LYNX_TEST_EXPORT bool ModuleEntry (void*) { return true; }
LYNX_TEST_EXPORT bool ModuleExit() { return true; }
// (the host's message thread, the modes "close...") View::ask
LYNX_TEST_EXPORT bool lynxTestAsk (const char* what, void (*fn) (void*), void* ctx)
{
    return View::shown != nullptr && View::shown->ask (what, fn, ctx);
}
}
