// A VST3 effect that crashes on purpose (round 190dt: LYNX's plugin crash guard on Linux / macOS, and Windows' SEH
// guard through JUCE's VST3 host). Main stereo in -> out at 0.5 gain, a 4-byte state ("LXV1"); no parameters, no
// editor. Built only against the VST3 SDK's pluginterfaces (no SDK helper classes), like lynx_test_sidechain_vst3.cpp.
// Environment variable LYNX_TEST_CRASH:
//   "process" - a null-pointer write (SIGSEGV / access violation) in the Nth process() call with audio,
//               N = LYNX_TEST_CRASH_AFTER (default 20); counted per loaded module, so an instance made again later
//               (LYNX's Reload) does not crash again
//   "memcpy"  - the same as a memcpy from a null pointer: the fault is inside the C library (what nih-plug did, #155)
//   "state"   - a null-pointer write when a saved state is loaded into it (IComponent::setState)
//   "thread"  - (Linux / macOS; round 190gg) in the Nth process() call it starts a thread of its own that writes to a
//               null pointer: a fault outside every call the host makes (LYNX --crashguardtest ... thread)
//   "runloop" - (Linux; round 190rf) it has an editor (an empty X11 view) that asks its frame for the host's run loop
//               (Linux::IRunLoop), keeps it, and releases it when the plugin terminates, as u-he's plugins do. JUCE
//               handed out the editor window itself, deleted with the editor: the release went through freed memory
//               (LYNX_TEST_CRASH=runloop LYNX --plugwintest "LYNX Test Crash.vst3" report.txt 2: the window opens, the
//               plugin is removed, it must not crash)
//   "editorclose" - (Linux; round 190rp) the same editor, but its IPlugView::removed() writes to a null pointer: a
//               plugin that faults in its own window code while its editor closes (the Cakewalk SI-* VST2 crash reports,
//               Vst2Editor::~Vst2Editor). LYNX_TEST_CRASH=editorclose LYNX --plugwintest "LYNX Test Crash.vst3" r.txt 2:
//               LYNX must survive the editor's close (the teardown runs inside the plugin guard)
//   "create"  - (round 190zo) a C++ exception thrown out of IComponent::setActive (true), i.e. while the host makes the
//               plugin ready (JUCE's prepareToPlay), as sonible smartReverb2 did on Windows: LYNX must switch it off and
//               keep running (LYNX --crashguardtest "LYNX Test Crash.vst3" report.txt create)
//   "init"    - (round 190zo) the same thrown out of IPluginBase::initialize, i.e. while the instance is being made
//               (on Windows "create" is raised as an MSVC C++ exception, SEH code 0xE06D7363: throwLikeMsvc; "init" is a
//               real throw, the model of a MinGW / zig-built plugin)
//
//   V=<JUCE>/modules/juce_audio_processors/format_types/VST3_SDK
//   Linux:   B="LYNX Test Crash.vst3/Contents/x86_64-linux"; mkdir -p "$B"
//            c++ -shared -fPIC -O2 -std=c++17 -I$V tools/testplugin/lynx_test_crash_vst3.cpp
//                $V/pluginterfaces/base/funknown.cpp -o "$B/LYNX Test Crash.so"                 (one line)
//   Windows: zig c++ -shared -O2 -std=c++17 -target x86_64-windows-gnu -I$V tools/testplugin/lynx_test_crash_vst3.cpp
//                $V/pluginterfaces/base/funknown.cpp -lole32 -o "LYNX Test Crash.vst3"          (one line)
//   then:    LYNX_TEST_CRASH=process LYNX --crashguardtest "LYNX Test Crash.vst3" report.txt
#define INIT_CLASS_IID
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/gui/iplugview.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#if ! defined(_WIN32)
 #include <pthread.h>
#endif

#if defined(_WIN32)
 #include <windows.h>
 #define LYNX_TEST_EXPORT __declspec (dllexport)
#else
 #define LYNX_TEST_EXPORT __attribute__ ((visibility ("default")))
#endif

#if defined(LYNX_TEST_VIEW)
 #include "lynx_test_view.h"
 #include <unistd.h>
#endif

using namespace Steinberg;

// Round 190zo (sub-round A): the C++ exception of "create". On Windows it is raised as an MSVC C++ exception (SEH code
// 0xE06D7363), as sonible smartReverb2 (an MSVC build) raised it: what LYNX's guard sees from a plugin built with Visual
// C++, whatever compiler builds this file. Elsewhere an ordinary throw. ("init" throws for real everywhere: on Windows
// the model of a plugin built with MinGW / zig, whose exception LYNX's own C++ runtime unwinds.)
[[noreturn]] static void throwLikeMsvc (const char* what)
{
#if defined(_WIN32)
    (void) what;
    RaiseException (0xE06D7363u, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    for (;;) {}
#else
    throw std::runtime_error (what);
#endif
}

using namespace Steinberg::Vst;

namespace
{
const FUID effectUid (0x4C594E58, 0x43524153, 0x48313930, 0x44545633); // "LYNXCRASH190DTV3"

// (read at every use: the host may change them between calls; on Windows from the process, not this DLL's C runtime)
const char* environment (const char* name, char (&buffer)[32])
{
#if defined(_WIN32)
    return GetEnvironmentVariableA (name, buffer, sizeof (buffer)) > 0 ? buffer : nullptr;
#else
    (void) buffer;
    return std::getenv (name);
#endif
}

bool crashMode (const char* what)
{
    char buffer[32] {};
    const char* value = environment ("LYNX_TEST_CRASH", buffer);
    return value != nullptr && std::strcmp (value, what) == 0;
}

int crashAfter()
{
    char buffer[32] {};
    const char* value = environment ("LYNX_TEST_CRASH_AFTER", buffer);
    const auto n = value != nullptr ? std::atoi (value) : 0;
    return n > 0 ? n : 20;
}

volatile int sink = 0;
std::atomic<int> processCalls { 0 }; // (per module)

#if defined(__GNUC__) || defined(__clang__)
__attribute__ ((noinline))
#endif
void nullWrite()
{
    volatile std::uintptr_t address = 0; // (opaque: a write to a constant null is undefined, and g++ drops the whole path)
    *reinterpret_cast<volatile int*> (address) = 1;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__ ((noinline))
#endif
void nullCopy()
{
    char to[64];
    const char* volatile from = nullptr;
    volatile std::size_t size = sizeof (to); // (a real call into the C library)
    std::memcpy (to, (const char*) from, size);
    sink = to[0];
}

#if ! defined(_WIN32)
void* faultingThread (void*)
{
    nullWrite();
    return nullptr;
}

void startFaultingThread()
{
    pthread_t thread;
    if (pthread_create (&thread, nullptr, faultingThread, nullptr) == 0)
        pthread_detach (thread);
}
#endif

void copyString (String128 to, const char* from)
{
    int i = 0;
    for (; from[i] != 0 && i < 127; ++i)
        to[i] = (char16) from[i];
    to[i] = 0;
}

class TestCrash final : public IComponent, public IAudioProcessor, public IEditController
{
public:
    // FUnknown
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IPluginBase::iid)
            || FUnknownPrivate::iidEqual (iid, IComponent::iid))
        {
            addRef();
            *obj = static_cast<IComponent*> (this);
            return kResultOk;
        }
        if (FUnknownPrivate::iidEqual (iid, IAudioProcessor::iid))
        {
            addRef();
            *obj = static_cast<IAudioProcessor*> (this);
            return kResultOk;
        }
        if (FUnknownPrivate::iidEqual (iid, IEditController::iid))
        {
            addRef();
            *obj = static_cast<IEditController*> (this);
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

    // IPluginBase
    tresult PLUGIN_API initialize (FUnknown*) override
    {
        if (crashMode ("init"))
            throw std::runtime_error ("LYNX Test Crash: init"); // (round 190zo: a real C++ throw on every platform)
        return kResultOk;
    }
    tresult PLUGIN_API terminate() override
    {
#if defined(__linux__)
        keepRunLoop (nullptr); // ("runloop": the run loop the view got from its frame, released only now)
#endif
        return kResultOk;
    }

    // IComponent: one stereo main input and output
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
        copyString (bus.name, dir == kOutput ? "Output" : "Input");
        return kResultOk;
    }
    tresult PLUGIN_API getRoutingInfo (RoutingInfo&, RoutingInfo&) override { return kNotImplemented; }
    tresult PLUGIN_API activateBus (MediaType, BusDirection, int32, TBool) override { return kResultOk; }
    tresult PLUGIN_API setActive (TBool state) override
    {
        if (state && crashMode ("create"))
            throwLikeMsvc ("LYNX Test Crash: create"); // (round 190zo)
        return kResultOk;
    }
    tresult PLUGIN_API setState (IBStream* stream) override
    {
        if (crashMode ("state"))
            nullWrite();
        char data[4] {};
        int32 read = 0;
        if (stream != nullptr)
            stream->read (data, 4, &read);
        return kResultOk;
    }
    tresult PLUGIN_API getState (IBStream* stream) override
    {
        int32 written = 0;
        return stream != nullptr ? stream->write (const_cast<char*> ("LXV1"), 4, &written) : kInvalidArgument;
    }

    // IAudioProcessor
    tresult PLUGIN_API setBusArrangements (SpeakerArrangement* ins, int32 numIns, SpeakerArrangement* outs, int32 numOuts) override
    {
        return numIns == 1 && numOuts == 1 && ins[0] == SpeakerArr::kStereo && outs[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API getBusArrangement (BusDirection, int32 index, SpeakerArrangement& arr) override
    {
        if (index != 0)
            return kInvalidArgument;
        arr = SpeakerArr::kStereo;
        return kResultOk;
    }
    tresult PLUGIN_API canProcessSampleSize (int32 size) override { return size == kSample32 ? kResultTrue : kResultFalse; }
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    tresult PLUGIN_API setupProcessing (ProcessSetup&) override { return kResultOk; }
    tresult PLUGIN_API setProcessing (TBool) override { return kResultOk; }
    uint32 PLUGIN_API getTailSamples() override { return 0; }

    tresult PLUGIN_API process (ProcessData& data) override
    {
        const auto n = data.numSamples;
        if (n <= 0 || data.numOutputs < 1 || data.outputs == nullptr || data.outputs[0].numChannels < 2)
            return kResultOk; // (a parameter flush)
        if (++processCalls == crashAfter())
        {
            if (crashMode ("process"))
                nullWrite();
            if (crashMode ("memcpy"))
                nullCopy();
#if ! defined(_WIN32)
            if (crashMode ("thread"))
                startFaultingThread();
#endif
        }
        auto& out = data.outputs[0];
        for (int c = 0; c < 2; ++c)
        {
            auto* to = out.channelBuffers32[c];
            const auto* from = data.numInputs > 0 && data.inputs != nullptr && data.inputs[0].numChannels > c
                                       && data.inputs[0].channelBuffers32 != nullptr
                                   ? data.inputs[0].channelBuffers32[c]
                                   : nullptr;
            if (to == nullptr)
                continue;
            for (int32 s = 0; s < n; ++s)
                to[s] = from != nullptr ? 0.5f * from[s] : 0.0f;
        }
        return kResultOk;
    }

    // IEditController (no parameters, no editor)
    tresult PLUGIN_API setComponentState (IBStream*) override { return kResultOk; }
    int32 PLUGIN_API getParameterCount() override { return 0; }
    tresult PLUGIN_API getParameterInfo (int32, ParameterInfo&) override { return kInvalidArgument; }
    tresult PLUGIN_API getParamStringByValue (ParamID, ParamValue, String128) override { return kInvalidArgument; }
    tresult PLUGIN_API getParamValueByString (ParamID, TChar*, ParamValue&) override { return kInvalidArgument; }
    ParamValue PLUGIN_API normalizedParamToPlain (ParamID, ParamValue v) override { return v; }
    ParamValue PLUGIN_API plainParamToNormalized (ParamID, ParamValue v) override { return v; }
    ParamValue PLUGIN_API getParamNormalized (ParamID) override { return 0.0; }
    tresult PLUGIN_API setParamNormalized (ParamID, ParamValue) override { return kResultOk; }
    tresult PLUGIN_API setComponentHandler (IComponentHandler*) override { return kResultOk; }
    IPlugView* PLUGIN_API createView (FIDString) override;

#if defined(__linux__)
    void keepRunLoop (Linux::IRunLoop* loop)
    {
        if (heldLoop != nullptr)
            heldLoop->release();
        heldLoop = loop;
    }
#endif

private:
    std::atomic<uint32> refs { 1 };
#if defined(__linux__)
    Linux::IRunLoop* heldLoop = nullptr;
#endif
};

#if defined(__linux__)
// "runloop": an empty X11 view that keeps its frame's run loop (held by the plugin until it terminates)
class RunLoopView final : public IPlugView
{
public:
    explicit RunLoopView (TestCrash& o) : owner (o) { owner.addRef(); }
    ~RunLoopView() { owner.release(); }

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
        return type != nullptr && std::strcmp (type, kPlatformTypeX11EmbedWindowID) == 0 ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API attached (void*, FIDString) override { return kResultOk; }
    tresult PLUGIN_API removed() override
    {
        if (crashOnRemove)
            *(volatile int*) nullptr = 1; // ("editorclose")
        return kResultOk;
    }
    bool crashOnRemove = false;
    tresult PLUGIN_API onWheel (float) override { return kResultFalse; }
    tresult PLUGIN_API onKeyDown (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API onKeyUp (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API getSize (ViewRect* size) override
    {
        if (size == nullptr)
            return kInvalidArgument;
        *size = ViewRect (0, 0, 240, 120);
        return kResultOk;
    }
    tresult PLUGIN_API onSize (ViewRect*) override { return kResultOk; }
    tresult PLUGIN_API onFocus (TBool) override { return kResultOk; }
    tresult PLUGIN_API setFrame (IPlugFrame* frame) override
    {
        Linux::IRunLoop* loop = nullptr;
        if (frame != nullptr && frame->queryInterface (Linux::IRunLoop::iid, (void**) &loop) == kResultOk && loop != nullptr)
            owner.keepRunLoop (loop);
        return kResultOk;
    }
    tresult PLUGIN_API canResize() override { return kResultFalse; }
    tresult PLUGIN_API checkSizeConstraint (ViewRect*) override { return kResultOk; }

private:
    TestCrash& owner;
    std::atomic<uint32> refs { 1 };
};
#endif

#if defined(LYNX_TEST_VIEW)
// LYNX_TEST_VIEW_KIND=handoff: three parts of the plugin listen to one file descriptor (as a toolkit's do to its connection). The
// one called first takes all three back during that call; the next timer registers them again. A host that then goes on through
// the list it had calls into memory it has let go of, or a listener that is no longer registered: that one ends the program.
struct SharedSource
{
    struct Listener final : public Linux::IEventHandler
    {
        tresult PLUGIN_API queryInterface (const TUID, void** obj) override { *obj = nullptr; return kNoInterface; }
        uint32 PLUGIN_API addRef() override { return 2; }
        uint32 PLUGIN_API release() override { return 1; }
        void PLUGIN_API onFDIsSet (Linux::FileDescriptor fd) override
        {
            if (! owner->registered)
            {
                std::fprintf (stderr, "lynx_test_crash_vst3: a listener was called after it was taken back\n");
                std::abort();
            }
            char byte;
            (void) ! ::read (fd, &byte, 1);
            owner->takeBack();
        }
        SharedSource* owner = nullptr;
    };

    void open (Linux::IRunLoop* l)
    {
        loop = l;
        for (auto& one : listeners)
            one.owner = this;
        if (::pipe (ends) != 0)
            loop = nullptr;
    }
    void next()
    {
        if (loop == nullptr || registered)
            return;
        registered = true;
        for (auto& one : listeners)
            loop->registerEventHandler (&one, ends[0]);
        (void) ! ::write (ends[1], "x", 1);
    }
    void takeBack()
    {
        registered = false;
        for (auto& one : listeners)
            loop->unregisterEventHandler (&one);
    }
    void close()
    {
        if (loop == nullptr)
            return;
        if (registered)
            takeBack();
        ::close (ends[0]);
        ::close (ends[1]);
        loop = nullptr;
    }
    Linux::IRunLoop* loop = nullptr;
    Listener listeners[3];
    int ends[2] {};
    bool registered = false;
};

// (LYNX --viewsizetest: a view that chooses its size and asks the host for it, see lynx_test_view.h)
class SizedView final : public IPlugView, public Linux::ITimerHandler
{
public:
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        *obj = nullptr;
        if (FUnknownPrivate::iidEqual (iid, FUnknown::iid) || FUnknownPrivate::iidEqual (iid, IPlugView::iid))
            *obj = static_cast<IPlugView*> (this);
        else if (FUnknownPrivate::iidEqual (iid, Linux::ITimerHandler::iid))
            *obj = static_cast<Linux::ITimerHandler*> (this);
        if (*obj == nullptr)
            return kNoInterface;
        addRef();
        return kResultOk;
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
        return type != nullptr && std::strcmp (type, kPlatformTypeX11EmbedWindowID) == 0 ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API attached (void* parent, FIDString) override
    {
        if (view_open (&view, (unsigned long) (std::uintptr_t) parent, width, height) == 0)
            return kResultFalse;
        if (frame != nullptr && frame->queryInterface (Linux::IRunLoop::iid, (void**) &loop) == kResultOk && loop != nullptr)
        {
            loop->registerTimer (this, 30);
            if (view_is ("handoff"))
                shared.open (loop);
        }
        return kResultOk;
    }
    tresult PLUGIN_API removed() override
    {
        if (loop != nullptr)
        {
            shared.close();
            loop->unregisterTimer (this);
            loop->release();
            loop = nullptr;
        }
        view_close (&view);
        return kResultOk;
    }
    void PLUGIN_API onTimer() override
    {
        int w = 0, h = 0;
        shared.next();
        if (! view_asked (&view, &w, &h) || frame == nullptr)
            return;
        ViewRect wanted (0, 0, w, h);
        frame->resizeView (this, &wanted); // (the host answers with onSize)
    }
    tresult PLUGIN_API onWheel (float) override { return kResultFalse; }
    tresult PLUGIN_API onKeyDown (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API onKeyUp (char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API getSize (ViewRect* size) override
    {
        *size = ViewRect (0, 0, width, height);
        return kResultOk;
    }
    tresult PLUGIN_API onSize (ViewRect* size) override
    {
        width = size->getWidth();
        height = size->getHeight();
        view_size (&view, width, height);
        return kResultOk;
    }
    tresult PLUGIN_API onFocus (TBool) override { return kResultOk; }
    tresult PLUGIN_API setFrame (IPlugFrame* f) override { frame = f; return kResultOk; }
    tresult PLUGIN_API canResize() override { return view_is ("fixed") ? kResultFalse : kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint (ViewRect* size) override
    {
        return kResultOk;
    }

private:
    TestView view {};
    SharedSource shared;
    IPlugFrame* frame = nullptr;
    Linux::IRunLoop* loop = nullptr;
    int width = 240, height = 120;
    std::atomic<uint32> refs { 1 };
};
#endif

IPlugView* PLUGIN_API TestCrash::createView (FIDString name)
{
#if defined(LYNX_TEST_VIEW)
    if (name != nullptr && std::strcmp (name, ViewType::kEditor) == 0)
        return new SizedView();
#endif
#if defined(__linux__)
    char buffer[32];
    const auto* mode = environment ("LYNX_TEST_CRASH", buffer);
    if (mode != nullptr && (std::strcmp (mode, "runloop") == 0 || std::strcmp (mode, "editorclose") == 0) && name != nullptr
        && std::strcmp (name, ViewType::kEditor) == 0)
    {
        auto* view = new RunLoopView (*this);
        view->crashOnRemove = std::strcmp (mode, "editorclose") == 0;
        return view;
    }
#else
    (void) name;
#endif
    return nullptr;
}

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
    int32 PLUGIN_API countClasses() override { return 1; }
    tresult PLUGIN_API getClassInfo (int32 index, PClassInfo* info) override
    {
        if (index != 0)
            return kInvalidArgument;
        std::memset (static_cast<void*> (info), 0, sizeof (*info));
        effectUid.toTUID (info->cid);
        info->cardinality = PClassInfo::kManyInstances;
        std::strcpy (info->category, kVstAudioEffectClass);
        std::strcpy (info->name, "LYNX Test Crash VST3");
        return kResultOk;
    }
    tresult PLUGIN_API getClassInfo2 (int32 index, PClassInfo2* info) override
    {
        if (index != 0)
            return kInvalidArgument;
        std::memset (static_cast<void*> (info), 0, sizeof (*info));
        effectUid.toTUID (info->cid);
        info->cardinality = PClassInfo::kManyInstances;
        std::strcpy (info->category, kVstAudioEffectClass);
        std::strcpy (info->name, "LYNX Test Crash VST3");
        std::strcpy (info->subCategories, "Fx");
        std::strcpy (info->vendor, "LYNX");
        std::strcpy (info->version, "1.0.0");
        std::strcpy (info->sdkVersion, "VST 3.7");
        return kResultOk;
    }
    tresult PLUGIN_API createInstance (FIDString cid, FIDString iid, void** obj) override
    {
        if (! FUnknownPrivate::iidEqual (cid, effectUid.toTUID()))
        {
            *obj = nullptr;
            return kNoInterface;
        }
        auto* effect = new TestCrash();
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
#if defined(_WIN32)
LYNX_TEST_EXPORT bool InitDll() { return true; }
LYNX_TEST_EXPORT bool ExitDll() { return true; }
#else
LYNX_TEST_EXPORT bool ModuleEntry (void*) { return true; }
LYNX_TEST_EXPORT bool ModuleExit() { return true; }
#endif
}
