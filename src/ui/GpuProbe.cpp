#include "ui/GpuProbe.h"

#include "platform/Paths.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #define PSAPI_VERSION 2 // GetProcessMemoryInfo from kernel32 (K32GetProcessMemoryInfo): no extra library
 #include <windows.h>
 #include <psapi.h>
 #include <dxgi1_4.h>
 #include <atomic>

namespace juce
{
extern std::atomic<int> lynxDirect2DImagesLive;            // juce_Direct2DImage_windows.cpp (patched, fix 732)
extern std::atomic<long long> lynxDirect2DImageBytesLive;  // (patched) their pixels, 4 bytes each
extern bool (*lynxRefuseBitmapForTest)();                  // (patched) true: makePages gets no bitmap
}
#endif

namespace lynx::gpuprobe
{
namespace
{
juce::String mb (double bytes)
{
    return bytes < 0.0 ? juce::String ("-1") : juce::String (bytes / 1048576.0, 1);
}

#if JUCE_WINDOWS
// the default adapter's video memory in use by this process (the adapter JUCE's Direct2D draws with), local and non-local
void videoMemory (double& local, double& nonLocal)
{
    local = nonLocal = -1.0;
    static HMODULE dxgi = LoadLibraryW (L"dxgi.dll"); // (loaded at run time: no link to dxgi.lib)
    if (dxgi == nullptr)
        return;
    using Create = HRESULT (WINAPI*) (REFIID, void**);
    const auto create = reinterpret_cast<Create> (reinterpret_cast<void*> (GetProcAddress (dxgi, "CreateDXGIFactory1")));
    IDXGIFactory1* factory = nullptr;
    if (create == nullptr || FAILED (create (__uuidof (IDXGIFactory1), reinterpret_cast<void**> (&factory))) || factory == nullptr)
        return;
    IDXGIAdapter1* adapter = nullptr;
    if (SUCCEEDED (factory->EnumAdapters1 (0, &adapter)) && adapter != nullptr)
    {
        IDXGIAdapter3* adapter3 = nullptr;
        if (SUCCEEDED (adapter->QueryInterface (__uuidof (IDXGIAdapter3), reinterpret_cast<void**> (&adapter3))) && adapter3 != nullptr)
        {
            DXGI_QUERY_VIDEO_MEMORY_INFO info {};
            if (SUCCEEDED (adapter3->QueryVideoMemoryInfo (0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)))
                local = (double) info.CurrentUsage;
            if (SUCCEEDED (adapter3->QueryVideoMemoryInfo (0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &info)))
                nonLocal = (double) info.CurrentUsage;
            adapter3->Release();
        }
        adapter->Release();
    }
    factory->Release();
}

juce::File refuseFile;
std::atomic<int> refused { 0 };

bool refuseNow()
{
    // (asked for every page Direct2D makes, on the message thread: the file is looked at every 100 ms at most)
    static double lookedAt = -1.0e9;
    static bool exists = false;
    if (const auto now = juce::Time::getMillisecondCounterHiRes(); now - lookedAt > 100.0)
    {
        exists = refuseFile.existsAsFile();
        lookedAt = now;
    }
    if (! exists)
        return false;
    refuseFile.getSiblingFile (refuseFile.getFileName() + ".count").replaceWithText ("refused=" + juce::String (++refused) + "\n");
    return true;
}
#endif
} // namespace

juce::String resourceLine()
{
#if JUCE_WINDOWS
    double local = -1.0, nonLocal = -1.0;
    videoMemory (local, nonLocal);
    PROCESS_MEMORY_COUNTERS_EX counters {};
    const auto privateBytes = GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof (counters))
                                  ? (double) counters.PrivateUsage : -1.0;
    DWORD handles = 0;
    GetProcessHandleCount (GetCurrentProcess(), &handles);
    return "d2d_images=" + juce::String (juce::lynxDirect2DImagesLive.load())
         + " d2d_image_mb=" + mb ((double) juce::lynxDirect2DImageBytesLive.load())
         + " gpu_local_mb=" + mb (local) + " gpu_nonlocal_mb=" + mb (nonLocal) + " private_mb=" + mb (privateBytes)
         + " gdi=" + juce::String ((int) GetGuiResources (GetCurrentProcess(), GR_GDIOBJECTS))
         + " user=" + juce::String ((int) GetGuiResources (GetCurrentProcess(), GR_USEROBJECTS))
         + " handles=" + juce::String ((int) handles);
#else
    return "d2d_images=-1 d2d_image_mb=-1 gpu_local_mb=-1 gpu_nonlocal_mb=-1 private_mb=-1 gdi=-1 user=-1 handles=-1";
#endif
}

void installRefuseSwitchIfAsked()
{
#if JUCE_WINDOWS
    const auto file = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_D2D_REFUSE", {});
    if (file.isEmpty() || ! platform::testMode() || ! juce::File::isAbsolutePath (file))
        return;
    refuseFile = juce::File (file);
    juce::lynxRefuseBitmapForTest = refuseNow;
#endif
}
} // namespace lynx::gpuprobe
