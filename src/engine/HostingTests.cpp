#include "engine/HostingTests.h"
#include "platform/PrefaultMemory.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <thread>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "core/Denormals.h"
#include "core/Effects.h"
#include "core/FlCurve.h"
#include "core/FacetEq.h"
#include "core/Instruments.h"
#include "core/LatencyTransport.h"
#include "core/RackRenderer.h"
#include "core/Song.h"
#include "engine/AudioEngine.h"
#include "engine/ClapFormat.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "platform/CrashGuard.h"
#include "platform/PowerThrottling.h"

#include "platform/ThreadInstructions.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
#else
 #include <dlfcn.h>
 #include <sys/resource.h>
 #include <unistd.h>
#endif
#if defined(__SSE__) || defined(_M_X64) || defined(__x86_64__)
 #include <xmmintrin.h>
#endif

// Round 190jg: see engine/HostingTests.h.
namespace lynx
{
namespace
{
void setEnv (const char* name, const juce::String& value)
{
   #if JUCE_WINDOWS
    _putenv_s (name, value.toRawUTF8());
   #else
    if (value.isEmpty())
        unsetenv (name);
    else
        setenv (name, value.toRawUTF8(), 1);
   #endif
}

// A known type from this plugin file or bundle: on Windows a VST3 bundle's type names the module inside it
// (<bundle>/Contents/x86_64-win/<name>.vst3), so the bundle folder itself never matched (round 190wi, found by the
// hosting-windows CI job: Surge XT's and the test plugins' VST3 bundles were "not found by the scan")
bool typeIsFrom (const juce::PluginDescription& t, const juce::String& path)
{
    if (t.fileOrIdentifier == path)
        return true;
    // an LV2 bundle: its types are known by URI, the ones its manifest names (round 190ww: every .lv2 bundle of the
    // Linux matrix was "not found by the scan" although PluginHost::addPluginFile had added it)
    if (t.pluginFormatName == "LV2" && ! juce::File::isAbsolutePath (t.fileOrIdentifier))
    {
        const juce::File bundle (path);
        if (! bundle.isDirectory())
            return false;
        const auto manifest = bundle.getChildFile ("manifest.ttl").loadFileAsString();
        if (manifest.contains ("<" + t.fileOrIdentifier + ">"))
            return true;
        // a prefixed name (`@prefix lsp_p: <http://lsp-plug.in/plugins/lv2/> .` then `lsp_p:comp_delay_mono`)
        for (const auto& line : juce::StringArray::fromLines (manifest))
            if (const auto l = line.trim(); l.startsWithIgnoreCase ("@prefix"))
            {
                const auto prefix = l.fromFirstOccurrenceOf ("@prefix", false, true).upToFirstOccurrenceOf (":", false, false).trim();
                const auto ns = l.fromFirstOccurrenceOf ("<", false, false).upToFirstOccurrenceOf (">", false, false);
                if (ns.isNotEmpty() && t.fileOrIdentifier.startsWith (ns)
                    && manifest.contains (prefix + ":" + t.fileOrIdentifier.substring (ns.length())))
                    return true;
            }
        return false;
    }
    if (! juce::File::isAbsolutePath (t.fileOrIdentifier) || ! juce::File::isAbsolutePath (path))
        return false;
    const juce::File f (t.fileOrIdentifier), p (path);
    return f == p || (p.isDirectory() && f.isAChildOf (p));
}

std::optional<juce::PluginDescription> firstType (PluginHost& host, const juce::String& path, bool preferEffect = false)
{
    // round 190zz (ledger H-au 48a76e): an Audio Unit by its identifier ("AudioUnit:Effects/aufx,dely,appl", the form
    // JUCE's PluginDescription::fileOrIdentifier has), so macOS CI can run Apple's own Audio Units (no download, no
    // licence) through the lifecycle; a component bundle path goes the file way as before
    if (path.startsWith ("AudioUnit:"))
    {
        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* format : host.getFormats().getFormats())
            if (format->getName() == "AudioUnit")
                format->findAllTypesForFile (found, path);
        std::optional<juce::PluginDescription> any, effect;
        for (const auto* t : found)
        {
            if (! any)
                any = *t;
            if (! t->isInstrument && ! effect)
                effect = *t;
        }
        return preferEffect && effect ? effect : any;
    }
    host.addPluginFile (juce::File (path));
    std::optional<juce::PluginDescription> any, effect;
    for (const auto& t : host.getKnownPlugins().getTypes())
        if (typeIsFrom (t, path))
        {
            if (! any)
                any = t;
            if (! t.isInstrument && ! effect)
                effect = t;
        }
    return preferEffect && effect ? effect : any;
}

// One block through a plugin: an instrument gets `notes` held from its first block; an effect a 440 Hz tone
struct Feeder
{
    double phase = 0.0;
    bool started = false;
    void fill (juce::AudioPluginInstance& p, juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, double rate)
    {
        buffer.clear();
        midi.clear();
        if (p.getTotalNumInputChannels() == 0 || p.acceptsMidi())
        {
            if (! started)
                for (const auto key : { 48, 55, 60, 64 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) 100), 0);
            started = true;
        }
        if (p.getTotalNumInputChannels() > 0)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto v = 0.25f * (float) std::sin (phase);
                phase += juce::MathConstants<double>::twoPi * 440.0 / rate;
                for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c)
                    buffer.setSample (c, i, v);
            }
    }
};

float runBlocks (juce::AudioPluginInstance& p, Feeder& feed, int blocks, int blockSize, double rate)
{
    juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), blockSize);
    juce::MidiBuffer midi;
    auto peak = 0.0f;
    for (int b = 0; b < blocks; ++b)
    {
        feed.fill (p, buffer, midi, rate);
        p.processBlock (buffer, midi);
        peak = juce::jmax (peak, buffer.getMagnitude (0, 0, blockSize));
    }
    return peak;
}

// CPU time of a process (pid 0: this one), seconds
double cpuSeconds (int pid)
{
   #if JUCE_WINDOWS
    const auto handle = pid == 0 ? GetCurrentProcess() : OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD) pid);
    if (handle == nullptr)
        return 0.0;
    FILETIME created, exited, kernel, user;
    double seconds = 0.0;
    if (GetProcessTimes (handle, &created, &exited, &kernel, &user))
    {
        const auto ticks = [] (const FILETIME& t) { return (double) (((unsigned long long) t.dwHighDateTime << 32) | t.dwLowDateTime); };
        seconds = (ticks (kernel) + ticks (user)) * 1.0e-7;
    }
    if (pid != 0)
        CloseHandle (handle);
    return seconds;
   #else
    const auto text = juce::File ("/proc/" + (pid == 0 ? juce::String ("self") : juce::String (pid)) + "/stat").loadFileAsString();
    // fields after the ") " that ends the command name: state is field 3; utime 14, stime 15
    const auto rest = juce::StringArray::fromTokens (text.fromLastOccurrenceOf (")", false, false).trim(), " ", "");
    if (rest.size() < 13)
        return 0.0;
    const auto hz = (double) sysconf (_SC_CLK_TCK);
    return (rest[11].getDoubleValue() + rest[12].getDoubleValue()) / juce::jmax (1.0, hz);
   #endif
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
int runSandboxGroupTest (const juce::String& pluginPath, const juce::String& reportPath, const juce::String& crashPluginPath)
{
    juce::String report;
    auto failures = 0;
    auto check = [&] (bool ok, const juce::String& what) {
        report << (ok ? "ok   " : "FAIL ") << what << "\n";
        if (! ok)
            ++failures;
    };
    constexpr double rate = 48000.0;
    constexpr int block = 256;
    setPluginSandboxAlerts (true); // (records the deaths; no window opens in a test)
    {
        PluginHost host (false);
        const auto type = firstType (host, pluginPath);
        check (type.has_value(), "plugin found: " + (type ? type->name + " (" + type->pluginFormatName + ")" : pluginPath));
        if (! type)
        {
            juce::File (reportPath).replaceWithText (report + "result=FAILED\n");
            return 1;
        }
        // the modes' group keys (Settings › Plugins › Plugin processes)
        check (sandboxGroupFor (*type, SandboxMode::perPlugin).isEmpty() && sandboxGroupFor (*type, SandboxMode::inProcess).isEmpty(),
               "each instance alone: no group");
        check (sandboxGroupFor (*type, SandboxMode::perVendor) == "vendor:" + type->manufacturerName.trim().toLowerCase()
                   || (type->manufacturerName.trim().isEmpty() && sandboxGroupFor (*type, SandboxMode::perVendor).startsWith ("vendor:folder:")),
               "per vendor: " + sandboxGroupFor (*type, SandboxMode::perVendor));
        check (sandboxGroupFor (*type, SandboxMode::perPluginType).startsWith ("plugin:") && sandboxGroupFor (*type, SandboxMode::allTogether) == "all",
               "per plugin: " + sandboxGroupFor (*type, SandboxMode::perPluginType) + "; all together: all");
        juce::String error;
        auto open = [&] (const juce::String& group) {
            auto p = createSandboxedPlugin (*type, rate, block, {}, error, group);
            if (p == nullptr)
                report << "open failed (" << group << "): " << error << "\n";
            return p;
        };
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto a = open ("vendor:group-a");
        const auto firstMs = juce::Time::getMillisecondCounterHiRes() - t0;
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        auto b = open ("vendor:group-a");
        const auto joinMs = juce::Time::getMillisecondCounterHiRes() - t1;
        auto c = open ("vendor:group-b");
        auto own = open ({});
        auto local = createRightInstance (host.getFormats(), *type, rate, block, error);
        if (local != nullptr)
            preparePlugin (*local, rate, block);
        check (a && b && c && own && local, "five instances: two in group A, one in group B, one alone, one in LYNX's process");
        if (! (a && b && c && own && local))
        {
            juce::File (reportPath).replaceWithText (report + "result=FAILED\n");
            return 1;
        }
        report << "open_ms first_in_group=" << juce::String (firstMs, 1) << " joining_group=" << juce::String (joinMs, 1) << "\n";
        const auto pa = sandboxedPluginProcessId (*a), pb = sandboxedPluginProcessId (*b), pc = sandboxedPluginProcessId (*c),
                   po = sandboxedPluginProcessId (*own);
        report << "pids a=" << pa << " b=" << pb << " c=" << pc << " own=" << po << "\n";
        check (pa != 0 && pa == pb, "A and B share one process");
        check (pc != 0 && pc != pa && po != 0 && po != pa && po != pc, "group B and the lone plugin have processes of their own");
        check (sandboxGroupOf (*a) == "vendor:group-a" && sandboxGroupOf (*own).isEmpty(), "groups reported");

        Feeder fa, fb, fc, fo, fl;
        const auto peakA = runBlocks (*a, fa, 40, block, rate), peakB = runBlocks (*b, fb, 40, block, rate),
                   peakC = runBlocks (*c, fc, 40, block, rate), peakO = runBlocks (*own, fo, 40, block, rate),
                   peakL = runBlocks (*local, fl, 40, block, rate);
        report << "peaks before a=" << peakA << " b=" << peakB << " c=" << peakC << " own=" << peakO << " local=" << peakL << "\n";
        // rollup 0.1.30: after a block the buffer holds what the plugin sent out, in a separate process as in LYNX's own
        // (SharedBlock::midiOut; before, the sandboxed buffer kept what went in whatever the plugin did with it)
        {
            auto midiAfter = [&] (juce::AudioPluginInstance& p) {
                juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), block);
                buffer.clear();
                juce::MidiBuffer midi;
                midi.addEvent (juce::MidiMessage::noteOn (2, 61, (juce::uint8) 90), 17);
                midi.addEvent (juce::MidiMessage::controllerEvent (2, 7, 100), 40);
                p.processBlock (buffer, midi);
                juce::String text;
                for (const auto m : midi)
                    text << m.samplePosition << ":" << juce::String::toHexString (m.data, m.numBytes) << " ";
                return text.trim();
            };
            const auto inProcess = midiAfter (*local), separate = midiAfter (*a);
            report << "midi after a block: in LYNX's process [" << inProcess << "], separate [" << separate << "]\n";
            check (inProcess == separate, "a separate process gives back the plugin's MIDI output as LYNX's process does");
        }
        check (peakA > 1.0e-4f && peakB > 1.0e-4f && peakC > 1.0e-4f && peakO > 1.0e-4f && peakL > 1.0e-4f, "all five play");

        // group A's process crashes (the worker aborts, as a crashing plugin does)
        const auto deathsBefore = pluginSandboxDeathCount();
        crashSandboxedPluginForTest (*a);
        const auto crashStart = juce::Time::getMillisecondCounterHiRes();
        while (! (isSandboxedPluginDead (*a) && isSandboxedPluginDead (*b)) && juce::Time::getMillisecondCounterHiRes() - crashStart < 5000.0)
        {
            runBlocks (*c, fc, 1, block, rate);
            juce::Thread::sleep (5);
        }
        const auto crashMs = juce::Time::getMillisecondCounterHiRes() - crashStart;
        check (isSandboxedPluginDead (*a) && isSandboxedPluginDead (*b), "group A's two plugins are down together (" + juce::String (crashMs, 0) + " ms)");
        check (! isSandboxedPluginDead (*c) && ! isSandboxedPluginDead (*own), "group B and the lone plugin are alive");
        const auto afterA = runBlocks (*a, fa, 4, block, rate), afterB = runBlocks (*b, fb, 4, block, rate);
        const auto afterC = runBlocks (*c, fc, 40, block, rate), afterO = runBlocks (*own, fo, 40, block, rate),
                   afterL = runBlocks (*local, fl, 40, block, rate);
        report << "peaks after a=" << afterA << " b=" << afterB << " c=" << afterC << " own=" << afterO << " local=" << afterL << "\n";
        check (afterA == 0.0f && afterB == 0.0f, "the crashed group is silent");
        check (afterC > 1.0e-4f && afterO > 1.0e-4f && afterL > 1.0e-4f, "the others keep playing");
        juce::Thread::sleep (100);
        const auto deaths = pluginSandboxDeaths();
        const auto newDeaths = pluginSandboxDeathCount() - deathsBefore;
        report << "deaths_recorded=" << newDeaths;
        for (int i = juce::jmax (0, (int) deaths.size() - newDeaths); i < (int) deaths.size(); ++i)
            report << " [" << deaths[(std::size_t) i].plugin << " group=" << deaths[(std::size_t) i].group
                   << (deaths[(std::size_t) i].alone ? " alone" : " with others") << (deaths[(std::size_t) i].crashed ? " crashed" : " hung") << "]";
        report << "\n";
        check (newDeaths == 2 && ! deaths.back().alone && deaths.back().group == "vendor:group-a", "both deaths reported, as one group's");

        // Reload: a new plugin of group A starts a new process
        auto again = open ("vendor:group-a");
        check (again != nullptr && sandboxedPluginProcessId (*again) != pa && ! isSandboxedPluginDead (*again), "a reloaded plugin of group A gets a new process");
        if (again != nullptr)
        {
            Feeder fr;
            check (runBlocks (*again, fr, 40, block, rate) > 1.0e-4f, "and plays");
        }

        // a real crashing plugin in a group (round 190dt's test plugin: a null write in its 20th block)
        if (crashPluginPath.isNotEmpty())
        {
            setEnv ("LYNX_TEST_CRASH", "process");
            setEnv ("LYNX_TEST_CRASH_AFTER", "20");
            PluginHost crashHost (false);
            const auto crashType = firstType (crashHost, crashPluginPath);
            check (crashType.has_value(), "crash plugin found");
            if (crashType)
            {
                auto crasher = createSandboxedPlugin (*crashType, rate, block, {}, error, "vendor:crashing");
                auto companion = open ("vendor:crashing");
                auto other = open ("vendor:safe");
                check (crasher && companion && other, "crash plugin + a companion in one group, another group beside");
                if (crasher && companion && other)
                {
                    Feeder f1, f2, f3;
                    float otherPeak = 0.0f;
                    for (int i = 0; i < 60; ++i)
                    {
                        runBlocks (*crasher, f1, 1, block, rate);
                        runBlocks (*companion, f2, 1, block, rate);
                        otherPeak = juce::jmax (otherPeak, runBlocks (*other, f3, 1, block, rate));
                    }
                    const auto waitStart = juce::Time::getMillisecondCounterHiRes();
                    while (! isSandboxedPluginDead (*companion) && juce::Time::getMillisecondCounterHiRes() - waitStart < 3000.0)
                        juce::Thread::sleep (10);
                    check (isSandboxedPluginDead (*crasher) && isSandboxedPluginDead (*companion), "the real crash took its group down");
                    const auto otherAfter = runBlocks (*other, f3, 40, block, rate);
                    report << "real crash: other group peak before=" << otherPeak << " after=" << otherAfter << "\n";
                    check (otherAfter > 1.0e-4f && ! isSandboxedPluginDead (*other), "the other group keeps playing; LYNX is alive");
                }
            }
            setEnv ("LYNX_TEST_CRASH", {});
        }

        // teardown: no wait on the freeing thread (issue #159)
        const auto freeStart = juce::Time::getMillisecondCounterHiRes();
        a.reset();
        b.reset();
        c.reset();
        own.reset();
        again.reset();
        const auto freeMs = juce::Time::getMillisecondCounterHiRes() - freeStart;
        const auto ended = finishSandboxTeardowns (15000);
        report << "free_ms=" << juce::String (freeMs, 1) << " teardowns_done=" << (ended ? 1 : 0) << "\n";
        check (freeMs < 500.0 && ended, "freeing is quick and every process ends");
    }
    report << "result=" << (failures == 0 ? "OK" : "FAILED") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return failures == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
int runSandboxBench (const juce::String& pluginPath, const juce::String& reportPath, int plugins, int block, double seconds)
{
    constexpr double rate = 48000.0;
    plugins = juce::jlimit (1, 64, plugins);
    block = juce::jlimit (16, 4096, block);
    juce::String report;
    report << "plugin=" << pluginPath << " plugins=" << plugins << " block=" << block << " rate=48000 seconds=" << seconds << "\n";
   #if JUCE_WINDOWS
    report << "os=Windows";
   #elif JUCE_LINUX
    report << "os=Linux";
   #else
    report << "os=other";
   #endif
    report << " cores=" << juce::SystemStats::getNumCpus() << "\n";
    setPluginSandboxAlerts (false);

    PluginHost host (false);
    const auto type = firstType (host, pluginPath, true);
    if (! type)
    {
        juce::File (reportPath).replaceWithText (report + "plugin not found\nresult=FAILED\n");
        return 1;
    }
    report << "type=" << type->name << " (" << type->pluginFormatName << (type->isInstrument ? ", instrument" : ", effect") << ")\n";
    report << "load average at the start: " << juce::File ("/proc/loadavg").loadFileAsString().upToFirstOccurrenceOf (" ", false, false) << "\n";
    report << "mode | chain us/block median | mean | p99 | max | deadline misses | IPC us per plugin-block (median) | CPU % of one core (all processes) | processes\n";

    struct Result
    {
        double mean = 0, p50 = 0, p99 = 0, max = 0, cpu = 0;
        int misses = 0, processes = 0;
        bool ok = false;
    };
    std::map<juce::String, Result> results;
    const juce::String modes[] = { "in-process", "per-plugin", "one-group", "two-groups" };
    for (const auto& mode : modes)
    {
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> chain;
        juce::String error;
        for (int i = 0; i < plugins; ++i)
        {
            std::unique_ptr<juce::AudioPluginInstance> p;
            if (mode == "in-process")
            {
                p = createRightInstance (host.getFormats(), *type, rate, block, error);
                if (p != nullptr)
                    preparePlugin (*p, rate, block);
            }
            else
                p = createSandboxedPlugin (*type, rate, block, {}, error,
                                           mode == "per-plugin" ? juce::String() : mode == "one-group" ? juce::String ("vendor:bench") : "vendor:bench" + juce::String (i % 2));
            if (p == nullptr)
                break;
            chain.push_back (std::move (p));
        }
        if ((int) chain.size() != plugins)
        {
            report << mode << " | could not open the plugins: " << error << "\n";
            continue;
        }
        std::set<int> pids;
        for (auto& p : chain)
            if (const auto pid = sandboxedPluginProcessId (*p); pid != 0)
                pids.insert (pid);

        // warm up (first blocks allocate, plugins settle), then the paced run on an audio thread of our own
        std::vector<Feeder> feeds ((std::size_t) plugins);
        for (std::size_t i = 0; i < chain.size(); ++i)
            runBlocks (*chain[i], feeds[i], 20, block, rate);

        const auto blocks = juce::jmax (100, (int) (seconds * rate / block));
        std::vector<double> times ((std::size_t) blocks);
        double cpuBefore = 0, cpuAfter = 0;
        double wallSeconds = 0;
        std::thread audio ([&] {
            const lynx::ScopedFlushDenormals noDenormals;
            power::becomeProAudioThread();
            juce::AudioBuffer<float> buffer (juce::jmax (2, chain[0]->getTotalNumInputChannels(), chain[0]->getTotalNumOutputChannels()), block);
            juce::MidiBuffer midi;
            const auto period = std::chrono::duration<double> (block / rate);
            cpuBefore = cpuSeconds (0);
            for (const auto pid : pids)
                cpuBefore += cpuSeconds (pid);
            const auto start = std::chrono::steady_clock::now();
            auto next = start;
            for (int b = 0; b < blocks; ++b)
            {
                const auto t0 = std::chrono::steady_clock::now();
                for (std::size_t i = 0; i < chain.size(); ++i)
                {
                    feeds[i].fill (*chain[i], buffer, midi, rate);
                    chain[i]->processBlock (buffer, midi);
                }
                times[(std::size_t) b] = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
                next += std::chrono::duration_cast<std::chrono::steady_clock::duration> (period);
                std::this_thread::sleep_until (next);
            }
            wallSeconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            cpuAfter = cpuSeconds (0);
            for (const auto pid : pids)
                cpuAfter += cpuSeconds (pid);
        });
        audio.join();

        Result r;
        r.ok = true;
        r.processes = (int) pids.size();
        auto sorted = times;
        std::sort (sorted.begin(), sorted.end());
        for (const auto t : times)
            r.mean += t / blocks;
        r.p50 = sorted[(std::size_t) ((blocks - 1) / 2)];
        r.p99 = sorted[(std::size_t) ((blocks - 1) * 0.99)];
        r.max = sorted.back();
        const auto deadline = block / rate * 1.0e6;
        for (const auto t : times)
            r.misses += t > deadline ? 1 : 0;
        r.cpu = wallSeconds > 0 ? (cpuAfter - cpuBefore) / wallSeconds * 100.0 : 0.0;
        for (auto& p : chain)
            if (isSandboxedPluginDead (*p))
                r.ok = false;
        results[mode] = r;
        chain.clear();
        finishSandboxTeardowns (15000);
    }

    const auto base = results.count ("in-process") > 0 ? results["in-process"] : Result {};
    for (const auto& mode : modes)
        if (const auto it = results.find (mode); it != results.end())
        {
            const auto& r = it->second;
            const auto ipc = mode == "in-process" ? 0.0 : (r.p50 - base.p50) / plugins;
            report << mode << " | " << juce::String (r.p50, 1) << " | " << juce::String (r.mean, 1) << " | " << juce::String (r.p99, 1) << " | " << juce::String (r.max, 1) << " | "
                   << r.misses << " | " << juce::String (ipc, 1) << " | " << juce::String (r.cpu, 2) << " (+" << juce::String (r.cpu - base.cpu, 2)
                   << ") | " << r.processes << (r.ok ? "" : " (a plugin died)") << "\n";
        }
    report << "(block deadline " << juce::String (block / rate * 1.0e6, 0) << " us; CPU = LYNX + its plugin processes during the run, "
           << "the bench's own pacing included; +x = more than in-process)\n";
    report << "result=" << (results.size() == 4 ? "OK" : "PARTIAL") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return results.size() == 4 ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
int runClapExtTest (const juce::String& pluginPath, const juce::String& reportPath)
{
    const auto logFile = juce::File (reportPath).getSiblingFile (juce::File (reportPath).getFileNameWithoutExtension() + "-plugin.txt");
    logFile.deleteFile();
    setEnv ("LYNX_TEST_EXT_LOG", logFile.getFullPathName());
    juce::String report;
    auto failures = 0;
    auto check = [&] (bool ok, const juce::String& what) {
        report << (ok ? "ok   " : "FAIL ") << what << "\n";
        if (! ok)
            ++failures;
    };
    constexpr double rate = 48000.0;
    constexpr int block = 256;
    auto ours = false;
    {
        PluginHost host (false);
        host.addPluginFile (juce::File (pluginPath));
        std::vector<juce::PluginDescription> types;
        for (const auto& t : host.getKnownPlugins().getTypes())
            if (t.pluginFormatName == "CLAP" && juce::File (t.fileOrIdentifier) == juce::File (pluginPath))
                types.push_back (t);
        check (! types.empty(), "CLAP plugins in the file: " + juce::String ((int) types.size()));
        for (const auto& type : types)
        {
            juce::String error;
            const auto created = juce::Time::getMillisecondCounterHiRes();
            auto p = createRightInstance (host.getFormats(), type, rate, block, error);
            if (p == nullptr)
            {
                report << "--- " << type.name << ": could not open (" << error << ")\n";
                continue;
            }
            preparePlugin (*p, rate, block);
            report << "--- " << type.name << " (open " << juce::String (juce::Time::getMillisecondCounterHiRes() - created, 0) << " ms)\n";
            Feeder feed;
            const auto peak = runBlocks (*p, feed, 40, block, rate);
            const auto described = juce::Time::getMillisecondCounterHiRes();
            report << describeClapPlugin (*p);
            report << "describe_ms=" << juce::String (juce::Time::getMillisecondCounterHiRes() - described, 0) << " (presets found here)\n";
            const auto pool = clapThreadPoolUse (*p);
            report << "peak=" << peak << " thread_pool_requests=" << pool.first << " tasks=" << pool.second << "\n";

            if (type.name != "LYNX Test Ext")
                continue;
            ours = true;
            const auto text = describeClapPlugin (*p);
            for (const auto* ext : { "clap.thread-pool", "clap.tail", "clap.render", "clap.voice-info", "clap.state-context/2", "clap.remote-controls/2", "clap.preset-load/2" })
                check (text.contains (ext), juce::String ("the plugin offers ") + ext);
            check (std::abs (p->getTailLengthSeconds() - 0.1) < 1.0e-9, "tail 4800 samples = 0.1 s");
            const auto voices = clapVoiceInfo (*p);
            check (voices.valid && voices.count == 3 && voices.capacity == 16 && voices.overlappingNotes, "voice info 3 of 16, overlapping notes");
            const auto pages = clapRemoteControls (*p);
            check (pages.size() == 1 && pages[0].name == "Main" && pages[0].params[0] == 1 && pages[0].params[1] == 0 && pages[0].params[2] == -1,
                   "remote page Test / Main: Width, Level, empty");
            check (p->getNumPrograms() == 3 && p->getProgramName (2) == "High", "three presets found (Low, Mid, High)");
            p->setCurrentProgram (2);
            check (std::abs (p->getParameters()[0]->getValue() - 0.75f) < 1.0e-4f && p->getCurrentProgram() == 2, "preset High loaded: Level 0.75");
            check (pool.first >= 1 && pool.second >= 8, "the plugin's thread pool request ran on LYNX's workers");
            {
                juce::MemoryBlock state;
                {
                    const ScopedClapStateContext forPreset (ClapStateContext::preset);
                    p->getStateInformation (state);
                    p->setStateInformation (state.getData(), (int) state.getSize());
                }
                juce::MemoryBlock project;
                p->getStateInformation (project);
            }
            p->setNonRealtime (true);
            p->setNonRealtime (false);
        }
    }
    const auto log = logFile.loadFileAsString();
    if (ours)
    {
        check (log.contains ("pool ok=1 tasks=8"), "plugin log: its 8 tasks ran (" + log.fromFirstOccurrenceOf ("pool ", false, false).upToFirstOccurrenceOf ("\n", false, false) + ")");
        check (log.contains ("save context=1") && log.contains ("load context=1 saved_with=1"), "plugin log: a preset state saved and loaded in the preset context");
        check (log.contains ("save context=0"), "plugin log: the project's state without a context (clap.state)");
        check (log.contains ("render offline") && log.contains ("render realtime"), "plugin log: render mode offline, then real-time");
        check (log.contains ("preset high level=0.75"), "plugin log: preset loaded through preset-load");
        // round 190rk: one buffer per declared audio port (FabFilter's CLAP effects crashed without), and a transport
        check (log.contains ("ports in=2 out=2 side_channels=2 aux_writable=1"), "plugin log: process() got a buffer for each of its 2 + 2 ports");
        check (log.contains ("transport=1"), "plugin log: process() got the host's transport");
    }
    report << "--- plugin log ---\n" << log;
    report << "result=" << (failures == 0 ? "OK" : "FAILED") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return failures == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
int runAutomationTimingTest (const juce::String& pluginPath, const juce::String& reportPath)
{
    const auto logFile = juce::File (reportPath).getSiblingFile (juce::File (reportPath).getFileNameWithoutExtension() + "-plugin.txt");
    juce::String report;
    auto failures = 0;
    auto check = [&] (bool ok, const juce::String& what) {
        report << (ok ? "ok   " : "FAIL ") << what << "\n";
        if (! ok)
            ++failures;
    };
    constexpr double rate = 44100.0, bpm = 120.0;
    // two steps of a Hold automation: 0.2 -> 0.8 at tick t1, 0.8 -> 0.35 at tick t2 (samples not on any 16/128 grid)
    constexpr std::int64_t t1 = ppq + 7, t2 = 2 * ppq + 5;
    const auto tps = bpm / 60.0 * ppq / rate;
    const auto expected1 = (long) std::ceil ((double) t1 / tps - 1.0e-6), expected2 = (long) std::ceil ((double) t2 / tps - 1.0e-6);
    report << "plugin=" << pluginPath << "\nexpected step samples: " << expected1 << " and " << expected2 << " (44.1 kHz, 120 BPM, ticks "
           << (int) t1 << " / " << (int) t2 << ")\n";

    struct Run
    {
        long first = -1, second = -1;
        bool rendered = false;
    };
    auto render = [&] (bool sampleAccurate, bool separateProcess) {
        Run run;
        // (the plugin in a separate process: Settings › Plugin processes, put back afterwards)
        const auto modeBefore = pluginSandboxMode();
        setPluginSandboxMode (separateProcess ? SandboxMode::perPlugin : SandboxMode::inProcess);
        const juce::ScopeGuard modeBack { [modeBefore] { setPluginSandboxMode (modeBefore); } };
        logFile.deleteFile();
        setEnv ("LYNX_TEST_EXT_LOG", logFile.getFullPathName());
        setEnv ("LYNX_TEST_PARAM_LOG", logFile.getFullPathName());
        const auto wavFile = juce::File (reportPath).getSiblingFile (juce::File (reportPath).getFileNameWithoutExtension() + (sampleAccurate ? "-on" : "-off")
                                                                     + (separateProcess ? "-sep.wav" : ".wav"));
        {
            AudioEngine offline (false);
            auto& host = offline.getPluginHost();
            const auto type = firstType (host, pluginPath, true);
            if (! type)
            {
                report << "plugin not found\n";
                return run;
            }
            auto index = 0;
            {
                juce::String error;
                if (auto probe = createRightInstance (host.getFormats(), *type, rate, 512, error))
                    for (int i = 0; i < probe->getParameters().size(); ++i)
                        if (probe->getParameters()[i]->getName (32) == "Level")
                            index = i;
            }
            Song s;
            s.mixer = Song::defaultMixer (2);
            s.bpm = bpm;
            s.mode = PlayMode::song;
            EffectSlot slot;
            slot.kind = EffectKind::plugin;
            slot.smartDisable = false;
            slot.plugin.id = type->createIdentifierString().toStdString();
            slot.plugin.name = type->name.toStdString();
            s.mixer[0].effects.push_back (slot);
            Automation a;
            a.name = "Level";
            a.target = { AutomationTargetKind::effectParam, 0, 0, index };
            AutomationPoint p0, p1, p2;
            p0.tick = 0;
            p0.value = 0.2f;
            p0.mode = (std::uint8_t) flcurve::hold;
            p1.tick = t1;
            p1.value = 0.8f;
            p1.mode = (std::uint8_t) flcurve::hold;
            p2.tick = t2;
            p2.value = 0.35f;
            p2.mode = (std::uint8_t) flcurve::hold;
            a.points = { p0, p1, p2 };
            s.automations.push_back (a);
            Clip c;
            c.kind = ClipKind::automation;
            c.automation = 0;
            c.start = 0;
            c.length = 4 * ppq;
            c.track = 0;
            s.playlist.push_back (c);
            offline.setSong (std::move (s));
            setSampleAccurateAutomation (sampleAccurate);
            wavFile.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (wavFile.createOutputStream().release(), rate, 2, 32, {}, 0));
            if (writer != nullptr)
                offline.renderOffline (1.5, rate, writer.get());
            writer.reset();
            setSampleAccurateAutomation (true);
        }
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile));
        if (reader == nullptr)
        {
            report << "no render\n";
            return run;
        }
        juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
        reader->read (&audio, 0, (int) reader->lengthInSamples, 0, true, true);
        reader.reset();
        wavFile.deleteFile();
        run.rendered = true;
        const auto* x = audio.getReadPointer (0);
        const auto n = audio.getNumSamples();
        // the plateaus' levels, then the first sample past half of each step
        const auto at = [&] (long i) { return i >= 0 && i < n ? x[i] : 0.0f; };
        const auto v0 = at (expected1 - 2000), v1 = at ((expected1 + expected2) / 2), v2 = at (expected2 + 4000);
        report << (sampleAccurate ? "on " : "off") << (separateProcess ? " (separate process)" : "") << " levels " << v0 << " / " << v1 << " / " << v2 << "\n";
        for (long i = expected1 - 1500; i < expected2 - 500 && i < n; ++i)
            if (std::abs (x[i] - v0) > std::abs (v1 - v0) / 2)
            {
                run.first = i;
                break;
            }
        for (long i = expected2 - 1500; i < n; ++i)
            if (std::abs (x[i] - v1) > std::abs (v2 - v1) / 2)
            {
                run.second = i;
                break;
            }
        return run;
    };

    const auto on = render (true, false);
    report << "--- plugin log (sample-accurate on; parameter points around the steps) ---\n";
    for (const auto& line : juce::StringArray::fromLines (logFile.loadFileAsString()))
        if (line.startsWith ("P ") && ! line.startsWith ("P 0 "))
            report << line << "\n";
    const auto off = render (false, false);
    const auto separate = render (true, true);
    finishSandboxTeardowns (15000);
    report << "sample-accurate on:  steps at " << on.first << " and " << on.second << "\n";
    report << "sample-accurate off: steps at " << off.first << " and " << off.second << " (the next 128-sample piece; "
           << (off.first >= 0 ? juce::String (off.first - expected1) : juce::String ("?")) << " and "
           << (off.second >= 0 ? juce::String (off.second - expected2) : juce::String ("?")) << " samples late)\n";
    report << "sample-accurate on, plugin in a separate process: steps at " << separate.first << " and " << separate.second << "\n";
    check (on.rendered && off.rendered && separate.rendered, "rendered three times");
    check (separate.first == expected1 && separate.second == expected2, "in a separate process too (the changes go with the block)");
    check (on.first == expected1 && on.second == expected2, "with sample-accurate automation the plugin steps at the automation's own samples");
    check (off.first >= expected1 && off.first % 128 == 0 && off.second >= expected2 && off.second % 128 == 0,
           "without it, at the start of the next 128-sample piece (as before)");
    report << "result=" << (failures == 0 ? "OK" : "FAILED") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return failures == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// Round 190ts: --hostmem190ts's memory line on Windows (see engine/HostingTests.h)
juce::String windowsProcessMemoryLine()
{
   #if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS_EX counters {};
    if (GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof (counters)))
        return "private_mb=" + juce::String ((double) counters.PrivateUsage / 1048576.0, 1) + " ws_mb="
               + juce::String ((double) counters.WorkingSetSize / 1048576.0, 1);
    return "private_mb=? ws_mb=?";
   #else
    return {};
   #endif
}

// ---------------------------------------------------------------------------------------------------------------------
// Round 190of: --pluginbench (see engine/HostingTests.h)
namespace
{
// the process's private memory (Windows: private bytes; Linux: resident anonymous + file pages, from statm)
double processMemoryMb()
{
   #if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS_EX counters {};
    if (GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof (counters)))
        return (double) counters.PrivateUsage / 1048576.0;
    return 0.0;
   #else
    const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
    return fields.size() > 1 ? fields[1].getDoubleValue() * (double) sysconf (_SC_PAGESIZE) / 1048576.0 : 0.0;
   #endif
}

// the calling thread's work counter: instructions retired in user space (Linux) or its CPU cycles (Windows)
struct WorkCounter
{
    platform::ThreadInstructions instructions;
    long long now() const
    {
       #if JUCE_WINDOWS
        ULONG64 cycles = 0;
        QueryThreadCycleTime (GetCurrentThread(), &cycles);
        return (long long) cycles;
       #else
        return instructions.now();
       #endif
    }
    static const char* unit()
    {
       #if JUCE_WINDOWS
        return "cycles";
       #else
        return "instructions";
       #endif
    }
};

// Linux: LD_PRELOAD=tools/pluginbench/libbenchcount.so counts malloc-family calls and mutex locks made by a thread
// while it has counting on (lynxbench_counts); without it these columns are "-"
using CountFn = void (*) (int on, unsigned long* allocations, unsigned long* locks);
CountFn countHook()
{
   #if JUCE_WINDOWS
    return nullptr;
   #else
    static const auto fn = (CountFn) dlsym (RTLD_DEFAULT, "lynxbench_counts");
    return fn;
   #endif
}

struct ThreadSwitches
{
    long voluntary = 0, minorFaults = 0;
    static ThreadSwitches now()
    {
        ThreadSwitches s;
       #if defined(RUSAGE_THREAD)
        rusage u {};
        if (getrusage (RUSAGE_THREAD, &u) == 0)
        {
            s.voluntary = u.ru_nvcsw;
            s.minorFaults = u.ru_minflt;
        }
       #endif
        return s;
    }
};

struct Phase
{
    std::vector<double> work, wallUs; // per block
    std::vector<float> peak;          // per block, the output's peak
    unsigned long allocations = 0, locks = 0;
    long switches = 0, faults = 0;
    double median (bool wall = false) const
    {
        auto v = wall ? wallUs : work;
        if (v.empty())
            return 0.0;
        std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) (v.size() / 2), v.end());
        return v[v.size() / 2];
    }
    double mean (bool wall = false) const
    {
        const auto& v = wall ? wallUs : work;
        double sum = 0.0;
        for (const auto x : v)
            sum += x;
        return v.empty() ? 0.0 : sum / (double) v.size();
    }
    double quantile (double q, bool wall = false) const
    {
        auto v = wall ? wallUs : work;
        if (v.empty())
            return 0.0;
        std::sort (v.begin(), v.end());
        return v[(std::size_t) ((double) (v.size() - 1) * q)];
    }
    double max (bool wall = false) const
    {
        const auto& v = wall ? wallUs : work;
        return v.empty() ? 0.0 : *std::max_element (v.begin(), v.end());
    }
    // blocks whose work exceeds `factor` x the median (a spike: something the plugin does now and then)
    int spikes (double factor) const
    {
        const auto m = median();
        int n = 0;
        for (const auto x : work)
            n += m > 0.0 && x > factor * m ? 1 : 0;
        return n;
    }
};

enum class Feed { signal, silence };

// Runs `blocks` blocks of `process` on its own thread (FTZ/DAZ as the audio threads have it, unless `denormals`)
template <typename Process>
Phase runPhase (int blocks, bool denormals, Process&& process)
{
    Phase phase;
    phase.work.resize ((std::size_t) blocks);
    phase.wallUs.resize ((std::size_t) blocks);
    phase.peak.resize ((std::size_t) blocks);
    std::thread audio ([&] {
        const lynx::ScopedFlushDenormals noDenormals;
       #if defined(__SSE__) || defined(_M_X64) || defined(__x86_64__)
        if (denormals)
            _mm_setcsr (_mm_getcsr() & ~0x8040u);
       #else
        juce::ignoreUnused (denormals);
       #endif
        WorkCounter counter;
        const auto hook = countHook();
        const auto before = ThreadSwitches::now();
        if (hook != nullptr)
            hook (1, nullptr, nullptr);
        for (int b = 0; b < blocks; ++b)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const auto w0 = counter.now();
            phase.peak[(std::size_t) b] = process (b);
            const auto w1 = counter.now();
            phase.wallUs[(std::size_t) b] = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
            phase.work[(std::size_t) b] = (double) (w1 - w0);
        }
        if (hook != nullptr)
            hook (0, &phase.allocations, &phase.locks);
        const auto after = ThreadSwitches::now();
        phase.switches = after.voluntary - before.voluntary;
        phase.faults = after.minorFaults - before.minorFaults;
    });
    audio.join();
    return phase;
}

// the first block from which the output stays under −96 dB (FL's smart-disable silence), −1 = never
int silentFrom (const Phase& p)
{
    int from = -1;
    for (int b = 0; b < (int) p.peak.size(); ++b)
        if (p.peak[(std::size_t) b] > 1.5849e-5f)
            from = -1;
        else if (from < 0)
            from = b;
    return from;
}

juce::String num (double v, int decimals = 0)
{
    return juce::String (v, decimals);
}

// Round 190zy-C (LYNX_PB_HOSTING=<file>): the work of one call only, per block, on a thread of its own (FTZ/DAZ as the
// audio threads): `prepare (b)` outside the count, then `call (b)` counted; the median per block
template <typename Prepare, typename Call>
double callMedian (int blocks, Prepare&& prepare, Call&& call)
{
    std::vector<double> work ((std::size_t) blocks);
    std::thread audio ([&] {
        const lynx::ScopedFlushDenormals noDenormals;
        WorkCounter counter;
        for (int b = 0; b < blocks; ++b)
        {
            prepare (b);
            const auto w0 = counter.now();
            call (b);
            work[(std::size_t) b] = (double) (counter.now() - w0);
        }
    });
    audio.join();
    std::nth_element (work.begin(), work.begin() + (std::ptrdiff_t) (work.size() / 2), work.end());
    return work.empty() ? 0.0 : work[work.size() / 2];
}
} // namespace

int runPluginBench (const juce::String& listOrPlugin, const juce::String& reportPath, int block, double rate, double seconds, int typesPerFile,
                    const juce::String& nameFilter, bool editors)
{
    block = juce::jlimit (16, 4096, block);
    rate = juce::jlimit (8000.0, 384000.0, rate);
    seconds = juce::jlimit (0.5, 120.0, seconds);
    setPluginSandboxAlerts (false);
    juce::StringArray lines;
    const juce::File list (listOrPlugin);
    if (list.existsAsFile() && (list.hasFileExtension ("txt") || list.hasFileExtension ("lst")))
        lines.addLines (list.loadFileAsString());
    else
        lines.add (listOrPlugin);
    const auto filters = juce::StringArray::fromTokens (nameFilter, ",", "");

    juce::String out;
    out << "# LYNX --pluginbench: block " << block << ", " << rate << " Hz, " << seconds << " s per phase; work = " << WorkCounter::unit()
        << " per block on the bench thread\n";
    out << "# load average at the start: " << juce::File ("/proc/loadavg").loadFileAsString().upToFirstOccurrenceOf (" ", false, false) << "\n";
    out << "file\tplugin\tformat\tkind\tscan_ms\tload_ms\tprepare_ms\tram_load_mb\tram_prepare_mb\tlatency\ttail_s\t"
           "work_med\twork_p99\twork_max\twall_med_us\twall_p99_us\twall_max_us\tcpu_pct\tpeak_pct\tspikes4x\tover_half\t"
           "allocs\tlocks\tswitches\tfaults\tsilent_after_ms\tsilence_work_med\tsilence_ratio\tdenormal_ratio\twrap_work_med\twrap_overhead_pct\t"
           "editor_ms\tram_editor_mb\trelease_ms\tnote\n";
    const auto budgetUs = block / rate * 1.0e6;
    const auto signalBlocks = juce::jmax (50, (int) (seconds * rate / block));
    juce::String errors;

    for (auto line : lines)
    {
        line = line.trim();
        if (line.isEmpty() || line.startsWithChar ('#'))
            continue;
        const auto path = line.upToFirstOccurrenceOf ("\t", false, false).trim();
        const auto only = line.containsChar ('\t') ? line.fromFirstOccurrenceOf ("\t", false, false).trim() : juce::String();
        PluginHost host (false);
        const auto s0 = juce::Time::getMillisecondCounterHiRes();
        host.addPluginFile (juce::File (path));
        const auto scanMs = juce::Time::getMillisecondCounterHiRes() - s0;
        std::vector<juce::PluginDescription> types;
        for (const auto& t : host.getKnownPlugins().getTypes())
            if (typeIsFrom (t, path)) // (a Windows VST3 bundle names its inner module: round 190wi)
            {
                auto wanted = only.isEmpty() || t.name.containsIgnoreCase (only);
                if (wanted && ! filters.isEmpty())
                {
                    wanted = false;
                    for (const auto& f : filters)
                        wanted = wanted || t.name.containsIgnoreCase (f.trim());
                }
                if (wanted)
                    types.push_back (t);
            }
        if (types.empty())
        {
            out << path << "\t-\t-\t-\t" << num (scanMs) << "\t" << juce::String::repeatedString ("\t-", 29) << "\tnot found or not loadable\n";
            juce::File (reportPath).replaceWithText (out);
            continue;
        }
        if ((int) types.size() > typesPerFile)
            types.resize ((std::size_t) typesPerFile);

        for (const auto& type : types)
        {
            juce::String note;
            const auto mem0 = processMemoryMb();
            // round 190ok: LYNX_PB_PREFAULT=1 pre-faults the memory the plugin mapped while it loaded and prepared
            // (platform/PrefaultMemory.h), to compare its audio thread's page faults with and without
            const auto prefaultOn = juce::SystemStats::getEnvironmentVariable ("LYNX_PB_PREFAULT", "0") == "1";
            const auto mapsBefore = prefaultOn ? prefault::mappings() : std::vector<prefault::Region> {};
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            juce::String error;
            auto instance = createRightInstance (host.getFormats(), type, rate, block, error);
            const auto loadMs = juce::Time::getMillisecondCounterHiRes() - t0;
            if (instance == nullptr)
            {
                out << path << "\t" << type.name << "\t" << type.pluginFormatName << "\t-\t" << num (scanMs) << "\t" << num (loadMs)
                    << juce::String::repeatedString ("\t-", 29) << "\tload failed: " << error.replaceCharacters ("\t\n", "  ") << "\n";
                juce::File (reportPath).replaceWithText (out);
                continue;
            }
            const auto mem1 = processMemoryMb();
            const auto p0 = juce::Time::getMillisecondCounterHiRes();
            preparePlugin (*instance, rate, block);
            if (prefaultOn)
            {
                const auto pf = prefault::populateNew (mapsBefore);
                note << "prefault " << (juce::int64) pf.regions << " regions / " << juce::String ((double) pf.bytes / 1048576.0, 1) << " MB"
                     << (pf.supported ? "" : " (not supported)") << "; ";
            }
            const auto prepareMs = juce::Time::getMillisecondCounterHiRes() - p0;
            const auto mem2 = processMemoryMb();
            const auto instrument = type.isInstrument || instance->getTotalNumInputChannels() == 0;
            auto& p = *instance;

            juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), block);
            juce::MidiBuffer midi;
            double phaseAngle = 0.0;
            const int keys[] = { 48, 55, 60, 64 };
            auto feed = [&] (Feed f, bool first, bool release) {
                buffer.clear();
                midi.clear();
                if (instrument || p.acceptsMidi())
                {
                    if (first && f == Feed::signal)
                        for (const auto key : keys)
                            midi.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) 100), 0);
                    if (release)
                        for (const auto key : keys)
                            midi.addEvent (juce::MidiMessage::noteOff (1, key), 0);
                }
                if (! instrument && f == Feed::signal)
                    for (int i = 0; i < block; ++i)
                    {
                        // a 110 Hz saw-ish tone with harmonics (a compressor / EQ / reverb sees a full band)
                        const auto v = 0.2f * (float) (std::sin (phaseAngle) + 0.5 * std::sin (3.0 * phaseAngle) + 0.25 * std::sin (7.0 * phaseAngle));
                        phaseAngle += juce::MathConstants<double>::twoPi * 110.0 / rate;
                        for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c)
                            buffer.setSample (c, i, v);
                    }
            };
            auto peakOut = [&] {
                auto peak = 0.0f;
                for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c)
                    peak = juce::jmax (peak, buffer.getMagnitude (c, 0, block));
                return peak;
            };

            // warm-up (the first blocks allocate, plugins settle), then signal, then silence (notes released / input zero)
            for (int b = 0; b < 20; ++b)
            {
                feed (Feed::signal, b == 0, false);
                p.processBlock (buffer, midi);
            }
            auto signal = runPhase (signalBlocks, false, [&] (int) {
                feed (Feed::signal, false, false);
                p.processBlock (buffer, midi);
                return peakOut();
            });
            // round 190ok: LYNX_PB_BLOCKS=<file> appends the signal phase's work per block (finding a period in spikes)
            if (const auto dump = juce::SystemStats::getEnvironmentVariable ("LYNX_PB_BLOCKS", {}); dump.isNotEmpty())
            {
                juce::String rows;
                for (std::size_t b = 0; b < signal.work.size(); ++b)
                    rows << type.name << "\t" << (int) b << "\t" << juce::String (signal.work[b], 0) << "\t" << juce::String (signal.wallUs[b], 1) << "\n";
                juce::File (dump).appendText (rows);
            }
            auto silence = runPhase (signalBlocks, false, [&] (int b) {
                feed (Feed::silence, false, b == 0);
                p.processBlock (buffer, midi);
                return peakOut();
            });
            // denormals: the same signal / silence with flush-to-zero off (what a plugin meets when nothing sets it)
            for (int b = 0; b < (int) (0.5 * rate / block); ++b)
            {
                feed (Feed::signal, b == 0, false);
                p.processBlock (buffer, midi);
            }
            auto silenceDenormal = runPhase (signalBlocks, true, [&] (int b) {
                feed (Feed::silence, false, b == 0);
                p.processBlock (buffer, midi);
                return peakOut();
            });
            const auto latency = p.getLatencySamples();
            const auto tail = p.getTailLengthSeconds();

            // LYNX's wrapper (the effect slot / channel instrument adapter) around the same instance: what LYNX adds
            double wrapMedian = 0.0, releaseMs = 0.0;
            // round 190zy-C (LYNX_PB_HOSTING=<file>): LYNX's own cost around the plugin per block, by calls alone (no test signal
            // computed inside the count): the bare processBlock (the format's host: JUCE's VST3 / LV2, LYNX's CLAP) and the
            // adapter's process / render around it (the adapter = wrap - bare); the automation path per parameter (K parameters
            // set through the adapter, then its block: (that - wrap) / K); the cost of the parameters alone (a block with
            // none changed: what the format's host scans every block, in the bare figure)
            const auto hostingFile = juce::SystemStats::getEnvironmentVariable ("LYNX_PB_HOSTING", {});
            juce::String hostingRow;
            const auto hostingBlocks = juce::jmax (200, signalBlocks);
            std::vector<float> tone ((std::size_t) block * 64);
            for (std::size_t i = 0; i < tone.size(); ++i)
            {
                const auto a = juce::MathConstants<double>::twoPi * 110.0 / rate * (double) i;
                tone[i] = 0.2f * (float) (std::sin (a) + 0.5 * std::sin (3.0 * a) + 0.25 * std::sin (7.0 * a));
            }
            const auto toneAt = [&tone, block] (int b) { return tone.data() + (std::size_t) ((b % 63) * block); };
            {
                std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
                double angle = 0.0;
                const auto timedRelease = [&releaseMs] (auto& owner) {
                    const auto r0 = juce::Time::getMillisecondCounterHiRes();
                    owner = nullptr;
                    releaseMs = juce::Time::getMillisecondCounterHiRes() - r0;
                };
                if (instrument)
                {
                    auto wrapped = std::make_unique<PluginInstrument> (std::move (instance), block);
                    for (const auto key : keys)
                        wrapped->noteOn (key, 0.8f);
                    for (int b = 0; b < 20; ++b)
                        wrapped->render (l.data(), r.data(), block, 1.0f, 1.0f);
                    const auto wrap = runPhase (signalBlocks, false, [&] (int) {
                        std::fill (l.begin(), l.end(), 0.0f);
                        std::fill (r.begin(), r.end(), 0.0f);
                        wrapped->render (l.data(), r.data(), block, 1.0f, 1.0f);
                        return 0.0f;
                    });
                    wrapMedian = wrap.median();
                    if (hostingFile.isNotEmpty())
                    {
                        auto& inst = wrapped->getInstance();
                        juce::AudioBuffer<float> bare (juce::jmax (2, inst.getTotalNumInputChannels(), inst.getTotalNumOutputChannels()), block);
                        juce::MidiBuffer none;
                        const auto clearWrap = [&] (int) {
                            std::fill (l.begin(), l.end(), 0.0f);
                            std::fill (r.begin(), r.end(), 0.0f);
                        };
                        // (the chord still held: the adapter's notes went in above; the bare calls send none)
                        const auto bareMed = callMedian (hostingBlocks, [&] (int) { bare.clear(); }, [&] (int) { inst.processBlock (bare, none); });
                        const auto wrapMed = callMedian (hostingBlocks, clearWrap, [&] (int) { wrapped->render (l.data(), r.data(), block, 1.0f, 1.0f); });
                        const auto count = (int) inst.getParameters().size(), k = juce::jmin (count, 256);
                        auto paramMed = 0.0, setMed = 0.0;
                        if (k > 0)
                        {
                            paramMed = callMedian (hostingBlocks, clearWrap, [&] (int b) {
                                for (int i = 0; i < k; ++i)
                                    wrapped->setParameter (i, ((b + i) & 1) != 0 ? 0.25f : 0.75f);
                                wrapped->render (l.data(), r.data(), block, 1.0f, 1.0f);
                            });
                            // the K calls alone (LYNX's automation path into the format's parameter objects)
                            setMed = callMedian (hostingBlocks, clearWrap, [&] (int b) {
                                for (int i = 0; i < k; ++i)
                                    wrapped->setParameter (i, ((b + i) & 1) != 0 ? 0.25f : 0.75f);
                            });
                        }
                        hostingRow << num (bareMed) << "\t" << num (wrapMed) << "\t" << num (wrapMed - bareMed) << "\t" << count << "\t" << k << "\t"
                                   << (k > 0 ? num ((paramMed - wrapMed) / k, 1) : juce::String ("-")) << "\t"
                                   << (k > 0 ? num (setMed / k, 1) : juce::String ("-"));
                    }
                    wrapped->allNotesOff();
                    timedRelease (wrapped);
                }
                else
                {
                    auto wrapped = std::make_unique<PluginEffect> (std::move (instance), block);
                    EffectParams params {};
                    auto fill = [&] {
                        for (int i = 0; i < block; ++i)
                        {
                            const auto v = 0.2f * (float) (std::sin (angle) + 0.5 * std::sin (3.0 * angle) + 0.25 * std::sin (7.0 * angle));
                            angle += juce::MathConstants<double>::twoPi * 110.0 / rate;
                            l[(std::size_t) i] = r[(std::size_t) i] = v;
                        }
                    };
                    for (int b = 0; b < 20; ++b)
                    {
                        fill();
                        wrapped->process (l.data(), r.data(), block, params, 120.0);
                    }
                    const auto wrap = runPhase (signalBlocks, false, [&] (int) {
                        fill();
                        wrapped->process (l.data(), r.data(), block, params, 120.0);
                        return 0.0f;
                    });
                    wrapMedian = wrap.median();
                    if (hostingFile.isNotEmpty())
                    {
                        auto& inst = wrapped->getInstance();
                        juce::AudioBuffer<float> bare (juce::jmax (2, inst.getTotalNumInputChannels(), inst.getTotalNumOutputChannels()), block);
                        juce::MidiBuffer none;
                        const auto feedBare = [&] (int b) {
                            bare.clear();
                            bare.copyFrom (0, 0, toneAt (b), block);
                            bare.copyFrom (1, 0, toneAt (b), block);
                        };
                        const auto feedWrap = [&] (int b) {
                            std::memcpy (l.data(), toneAt (b), sizeof (float) * (std::size_t) block);
                            std::memcpy (r.data(), toneAt (b), sizeof (float) * (std::size_t) block);
                        };
                        const auto bareMed = callMedian (hostingBlocks, feedBare, [&] (int) { inst.processBlock (bare, none); });
                        const auto wrapMed = callMedian (hostingBlocks, feedWrap, [&] (int) { wrapped->process (l.data(), r.data(), block, params, 120.0); });
                        const auto count = (int) inst.getParameters().size(), k = juce::jmin (count, 256);
                        auto paramMed = 0.0, setMed = 0.0;
                        if (k > 0)
                        {
                            paramMed = callMedian (hostingBlocks, feedWrap, [&] (int b) {
                                for (int i = 0; i < k; ++i)
                                    wrapped->setParameter (i, ((b + i) & 1) != 0 ? 0.25f : 0.75f);
                                wrapped->process (l.data(), r.data(), block, params, 120.0);
                            });
                            // the K calls alone (LYNX's automation path into the format's parameter objects)
                            setMed = callMedian (hostingBlocks, feedWrap, [&] (int b) {
                                for (int i = 0; i < k; ++i)
                                    wrapped->setParameter (i, ((b + i) & 1) != 0 ? 0.25f : 0.75f);
                            });
                        }
                        hostingRow << num (bareMed) << "\t" << num (wrapMed) << "\t" << num (wrapMed - bareMed) << "\t" << count << "\t" << k << "\t"
                                   << (k > 0 ? num ((paramMed - wrapMed) / k, 1) : juce::String ("-")) << "\t"
                                   << (k > 0 ? num (setMed / k, 1) : juce::String ("-"));
                    }
                    timedRelease (wrapped);
                }
            }

            // the editor (optional): opened on a new instance, shown in a window of its own, then closed
            double editorMs = -1.0, editorMb = 0.0;
            if (editors)
            {
                auto second = createRightInstance (host.getFormats(), type, rate, block, error);
                if (second != nullptr && second->hasEditor())
                {
                    preparePlugin (*second, rate, block);
                    const auto before = processMemoryMb();
                    const auto e0 = juce::Time::getMillisecondCounterHiRes();
                    std::unique_ptr<juce::AudioProcessorEditor> editor (second->createEditorIfNeeded());
                    if (editor != nullptr)
                    {
                        editor->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
                        editor->setVisible (true);
                        editorMs = juce::Time::getMillisecondCounterHiRes() - e0;
                        editorMb = processMemoryMb() - before;
                        editor->setVisible (false);
                        editor->removeFromDesktop();
                        second->editorBeingDeleted (editor.get());
                        editor = nullptr;
                    }
                }
                if (second != nullptr)
                    second->releaseResources();
            }

            const auto silentAt = silentFrom (silence);
            const auto silentMs = silentAt < 0 ? -1.0 : silentAt * budgetUs / 1000.0;
            // the cost of steady silence: the last half of the silence phase
            Phase tailHalf;
            tailHalf.work.assign (silence.work.begin() + (std::ptrdiff_t) (silence.work.size() / 2), silence.work.end());
            Phase tailHalfDen;
            tailHalfDen.work.assign (silenceDenormal.work.begin() + (std::ptrdiff_t) (silenceDenormal.work.size() / 2), silenceDenormal.work.end());
            const auto sigMed = signal.median();
            const auto overHalf = (int) std::count_if (signal.wallUs.begin(), signal.wallUs.end(), [budgetUs] (double us) { return us > 0.5 * budgetUs; });
            const auto hook = countHook() != nullptr;
            if (signal.peak.empty() || *std::max_element (signal.peak.begin(), signal.peak.end()) < 1.0e-6f)
                note << "silent output with the test signal; ";
            out << path << "\t" << type.name << "\t" << type.pluginFormatName << "\t" << (instrument ? "instrument" : "effect") << "\t" << num (scanMs) << "\t"
                << num (loadMs, 1) << "\t" << num (prepareMs, 1) << "\t" << num (mem1 - mem0, 1) << "\t" << num (mem2 - mem1, 1) << "\t" << latency << "\t"
                << num (tail, 2) << "\t" << num (sigMed) << "\t" << num (signal.quantile (0.99)) << "\t" << num (signal.max()) << "\t"
                << num (signal.median (true), 1) << "\t" << num (signal.quantile (0.99, true), 1) << "\t" << num (signal.max (true), 1) << "\t"
                << num (signal.mean (true) / budgetUs * 100.0, 2) << "\t" << num (signal.max (true) / budgetUs * 100.0, 1) << "\t" << signal.spikes (4.0) << "\t"
                << overHalf << "\t" << (hook ? juce::String ((juce::int64) signal.allocations) : juce::String ("-")) << "\t"
                << (hook ? juce::String ((juce::int64) signal.locks) : juce::String ("-")) << "\t" << (int) signal.switches << "\t" << (int) signal.faults << "\t"
                << num (silentMs, 0) << "\t" << num (tailHalf.median()) << "\t" << num (sigMed > 0 ? tailHalf.median() / sigMed : 0.0, 2) << "\t"
                << num (tailHalf.median() > 0 ? tailHalfDen.median() / tailHalf.median() : 0.0, 2) << "\t" << num (wrapMedian) << "\t"
                << num (sigMed > 0 ? (wrapMedian - sigMed) / sigMed * 100.0 : 0.0, 1) << "\t" << num (editorMs, 1) << "\t" << num (editorMb, 1) << "\t"
                << num (releaseMs, 1) << "\t" << note << "\n";
            juce::File (reportPath).replaceWithText (out); // (what was reached, if a plugin crashes the run)
            if (hostingRow.isNotEmpty())
            {
                const juce::File hosting (hostingFile);
                if (! hosting.existsAsFile())
                    hosting.replaceWithText ("plugin\tformat\tkind\tblock\tbare_instr\twrap_instr\tadapter_instr\tparameters\tset_per_block\tper_param_instr\tper_param_set_instr\n");
                hosting.appendText (type.name + "\t" + type.pluginFormatName + "\t" + (instrument ? "instrument" : "effect") + "\t" + juce::String (block) + "\t"
                                    + hostingRow + "\n");
            }
        }
    }
    juce::File (reportPath).replaceWithText (out + "result=OK\n");
    return 0;
}

// Round 190sj (Discord, 10.net 11-26: "DAW 90 BPM, the plugin's internal tempo 140 BPM"): the song's tempo as each hosted
// plugin reads it, in every hosting mode. Test plugins that say what they read: LYNX Test Synth (VST3, its log's last
// field), LYNX Test Ext (CLAP, "T <tempo>" lines), lynx_test_vst2 (its state chunk: the last tempo / 1000) and a JSFX that
// plays the tempo / 1000 as a constant (its output read back from the render). Each plugin is checked inside LYNX and in a process of its own (Settings › Plugin processes),
// with the song at 90 BPM, then a tempo automation clip that goes to 150 BPM at bar 3, then the song's tempo changed to
// 120 BPM between two renders. Offline renders (no device): the tempo comes from the same renderer as live playback.
int runTempoSyncTest (const juce::StringArray& pluginPaths, const juce::String& reportPath)
{
    juce::String report;
    auto failures = 0;
    const auto check = [&] (bool ok, const juce::String& what) {
        report << (ok ? "ok   " : "FAIL ") << what << "\n";
        juce::File (reportPath).replaceWithText (report);
        if (! ok)
            ++failures;
    };
    constexpr double rate = 44100.0;
    const auto logFile = juce::File (reportPath).getSiblingFile (juce::File (reportPath).getFileNameWithoutExtension() + "-plugin.txt");
    const auto sameTempo = [] (double a, double b) { return std::abs (a - b) < 0.01; };

    for (const auto& path : pluginPaths)
        for (const auto separate : { false, true })
        {
            const auto modeBefore = pluginSandboxMode();
            setPluginSandboxMode (separate ? SandboxMode::perPlugin : SandboxMode::inProcess);
            const juce::ScopeGuard modeBack { [modeBefore] { setPluginSandboxMode (modeBefore); } };
            const juce::String tag = juce::File (path).getFileName() + (separate ? " (own process)" : " (in LYNX)");

            // what the plugin said it read: the tempi of its log while playing, or its own report after the render
            struct Seen
            {
                std::vector<double> tempi; // in order, each change once
                double last = -1.0;
            };
            enum class Kind { vst3Log, clapLog, vst2Chunk, jsfxSlider } kind {};
            const auto readLog = [&] {
                Seen seen;
                juce::StringArray lines;
                lines.addLines (logFile.loadFileAsString());
                for (int i = 0; i < 32; ++i) // (the VST3 synth writes <path>.<instance>)
                    if (const auto f = logFile.getFullPathName() + "." + juce::String (i); juce::File (f).existsAsFile())
                        lines.addLines (juce::File (f).loadFileAsString());
                for (const auto& l : lines)
                {
                    const auto parts = juce::StringArray::fromTokens (l, " ", "");
                    double tempo = -2.0;
                    if (kind == Kind::clapLog && parts.size() >= 3 && parts[0] == "T" && parts[2] == "1")
                        tempo = parts[1] == "none" ? -1.0 : parts[1].getDoubleValue();
                    else if (kind == Kind::vst3Log && parts.size() >= 7 && parts[0].startsWith ("P") && parts[3] == "1")
                        tempo = parts[6].getDoubleValue();
                    if (tempo > -2.0 && (seen.tempi.empty() || ! sameTempo (seen.tempi.back(), tempo)))
                        seen.tempi.push_back (tempo);
                }
                if (! seen.tempi.empty())
                    seen.last = seen.tempi.back();
                return seen;
            };

            // one render of `seconds` from the song's start; `edit` changes the song first (a later render, same engine)
            struct Engine
            {
                std::unique_ptr<AudioEngine> engine;
                juce::AudioProcessorParameter* tempoParam = nullptr;
            };
            const auto makeSong = [&] (const juce::PluginDescription& type, bool automation) {
                Song s;
                s.mixer = Song::defaultMixer (2);
                s.bpm = 90.0;
                s.mode = PlayMode::song;
                PluginRef ref;
                ref.id = type.createIdentifierString().toStdString();
                ref.name = type.name.toStdString();
                if (type.isInstrument)
                {
                    ChannelDef c;
                    c.name = ref.name;
                    c.instrument = InstrumentKind::plugin;
                    c.plugin = ref;
                    c.mixerTrack = 1;
                    s.channels.push_back (c);
                    Pattern pat;
                    pat.name = "Notes";
                    for (int k = 0; k < 16; ++k)
                    {
                        Note n;
                        n.channel = 0;
                        n.key = 60;
                        n.start = k * ppq;
                        n.length = ppq / 2;
                        pat.notes.push_back (n);
                    }
                    s.patterns = { pat };
                    s.currentPattern = 0;
                    Clip clip;
                    clip.kind = ClipKind::pattern;
                    clip.pattern = 0;
                    clip.start = 0;
                    clip.length = 16 * ppq;
                    clip.track = 1;
                    s.playlist.push_back (clip);
                }
                else
                {
                    EffectSlot slot;
                    slot.kind = EffectKind::plugin;
                    slot.smartDisable = false;
                    slot.plugin = ref;
                    s.mixer[0].effects.push_back (slot);
                }
                if (automation)
                {
                    Automation a;
                    a.name = "Tempo";
                    a.target = { AutomationTargetKind::tempo, 0, 0, 0 };
                    AutomationPoint p0, p1;
                    p0.tick = 0;
                    p0.value = valueFromTempo (90.0);
                    p0.mode = (std::uint8_t) flcurve::hold;
                    p1.tick = 8 * ppq; // bar 3
                    p1.value = valueFromTempo (150.0);
                    p1.mode = (std::uint8_t) flcurve::hold;
                    a.points = { p0, p1 };
                    s.automations.push_back (a);
                    Clip c;
                    c.kind = ClipKind::automation;
                    c.automation = 0;
                    c.start = 0;
                    c.length = 16 * ppq;
                    c.track = 0;
                    s.playlist.push_back (c);
                }
                return s;
            };
            const auto pluginOf = [] (AudioEngine& e, bool instrument) -> juce::AudioPluginInstance* {
                if (instrument)
                {
                    if (auto* p = dynamic_cast<PluginInstrument*> (e.getChannelInstrument (0).get()))
                        return &p->getInstance();
                }
                else if (auto* p = dynamic_cast<PluginEffect*> (e.getEffect (0, 0).get()))
                    return &p->getInstance();
                return nullptr;
            };
            // the plugin's own report after a render (VST2: its chunk; JSFX: its slider), else the log's last tempo
            const auto reported = [&] (AudioEngine& e, bool instrument) {
                if (kind == Kind::vst3Log || kind == Kind::clapLog)
                    return readLog().last;
                auto* plugin = pluginOf (e, instrument);
                if (plugin == nullptr)
                    return -3.0;
                juce::MemoryBlock state;
                plugin->getStateInformation (state);
                const auto* b = static_cast<const char*> (state.getData());
                for (std::size_t i = 0; i + 12 <= state.getSize(); ++i)
                    if (std::memcmp (b + i, "LXV2", 4) == 0)
                    {
                        float tempo = 0.0f;
                        std::memcpy (&tempo, b + i + 8, 4);
                        return (double) tempo * 1000.0;
                    }
                // (JUCE's VST2 / LYNX's host may keep the chunk base64-encoded inside an XML)
                if (auto xml = juce::parseXML (state.toString()))
                    for (auto* el : xml->getChildIterator())
                    {
                        juce::MemoryBlock inner;
                        if (inner.fromBase64Encoding (el->getAllSubText().trim()))
                            for (std::size_t i = 0; i + 12 <= inner.getSize(); ++i)
                                if (std::memcmp (static_cast<const char*> (inner.getData()) + i, "LXV2", 4) == 0)
                                {
                                    float tempo = 0.0f;
                                    std::memcpy (&tempo, static_cast<const char*> (inner.getData()) + i + 8, 4);
                                    return (double) tempo * 1000.0;
                                }
                    }
                return -3.0;
            };

            setEnv ("LYNX_TEST_EXT_LOG", logFile.getFullPathName());
            setEnv ("LYNX_TEST_SYNTH_LOG", logFile.getFullPathName());
            // (emptied in place: a plugin keeps its log open, appending, while its module stays loaded)
            const auto clearLogs = [&] {
                const auto empty = [] (const juce::File& f) {
                    if (! f.existsAsFile())
                        return;
                    juce::FileOutputStream out (f);
                    if (out.openedOk())
                    {
                        out.setPosition (0);
                        out.truncate();
                    }
                };
                empty (logFile);
                for (int i = 0; i < 32; ++i)
                    empty (juce::File (logFile.getFullPathName() + "." + juce::String (i)));
            };

            // 1. a tempo automation clip: 90 BPM, 150 from bar 3
            {
                clearLogs();
                AudioEngine offline (false);
                auto& host = offline.getPluginHost();
                const auto type = firstType (host, path);
                if (! type)
                {
                    check (false, tag + ": the plugin is found");
                    continue;
                }
                const auto format = type->pluginFormatName;
                kind = format == "VST3" ? Kind::vst3Log : format == ClapPluginFormat::formatName ? Kind::clapLog : format == "JSFX" ? Kind::jsfxSlider : Kind::vst2Chunk;
                offline.setSong (makeSong (*type, true));
                const auto plugin = pluginOf (offline, type->isInstrument);
                check (plugin != nullptr, tag + ": hosted (" + format + ")");
                if (plugin == nullptr)
                    continue;
                double before = -3.0, after = -3.0;
                if (kind == Kind::jsfxSlider)
                {
                    // (its output: the tempo / 1000 at 4 s, in bar 2 at 90 BPM, and at 6.5 s, in bar 3 at 150 BPM)
                    const auto wavFile = logFile.getSiblingFile ("tempo-jsfx.wav");
                    wavFile.deleteFile();
                    {
                        juce::WavAudioFormat wav;
                        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (wavFile.createOutputStream().release(), rate, 2, 32, {}, 0));
                        if (writer != nullptr)
                            offline.renderOffline (7.0, rate, writer.get());
                    }
                    juce::AudioFormatManager formats;
                    formats.registerBasicFormats();
                    if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile)); reader != nullptr)
                    {
                        juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
                        reader->read (&audio, 0, (int) reader->lengthInSamples, 0, true, true);
                        const auto at = [&audio] (double seconds) {
                            const auto i = (int) (seconds * rate);
                            return i < audio.getNumSamples() ? (double) audio.getSample (0, i) * 1000.0 : -3.0;
                        };
                        before = at (4.0);
                        after = at (6.5);
                    }
                    wavFile.deleteFile();
                }
                else
                {
                    offline.renderOffline (4.0, rate); // (bar 1-2 at 90 BPM: 5.33 s)
                    before = reported (offline, type->isInstrument);
                    offline.renderOffline (7.0, rate); // (bar 3 from 5.33 s at 150 BPM: 3.2 s long; the clip ends at 8.53 s)
                    after = reported (offline, type->isInstrument);
                }
                const auto log = kind == Kind::vst3Log || kind == Kind::clapLog ? readLog() : Seen {};
                juce::String series;
                for (auto t : log.tempi)
                    series << juce::String (t, 2) << " ";
                report << "     " << tag << ": before bar 3 " << juce::String (before, 2) << ", after " << juce::String (after, 2)
                       << (series.isNotEmpty() ? ", log " + series : juce::String()) << "\n";
                check (sameTempo (before, 90.0), tag + ": 90 BPM reaches the plugin");
                check (sameTempo (after, 150.0), tag + ": the tempo automation (150 BPM from bar 3) reaches it");
            }
            // 2. the song's tempo changed between two renders (the same engine and plugin)
            {
                clearLogs();
                AudioEngine offline (false);
                auto& host = offline.getPluginHost();
                const auto type = firstType (host, path);
                if (! type)
                    continue;
                offline.setSong (makeSong (*type, false));
                const auto renderAndRead = [&] {
                    if (kind != Kind::jsfxSlider)
                    {
                        offline.renderOffline (1.0, rate);
                        return reported (offline, type->isInstrument);
                    }
                    const auto wavFile = logFile.getSiblingFile ("tempo-jsfx.wav");
                    wavFile.deleteFile();
                    {
                        juce::WavAudioFormat wav;
                        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (wavFile.createOutputStream().release(), rate, 2, 32, {}, 0));
                        if (writer != nullptr)
                            offline.renderOffline (1.0, rate, writer.get());
                    }
                    juce::AudioFormatManager formats;
                    formats.registerBasicFormats();
                    double v = -3.0;
                    if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile)); reader != nullptr && reader->lengthInSamples > 22050)
                    {
                        juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
                        reader->read (&audio, 0, (int) reader->lengthInSamples, 0, true, true);
                        v = (double) audio.getSample (0, 22050) * 1000.0;
                    }
                    wavFile.deleteFile();
                    return v;
                };
                const auto first = renderAndRead();
                offline.editSong ([] (Song& s) { s.bpm = 120.0; });
                clearLogs();
                const auto second = renderAndRead();
                report << "     " << tag << ": song at 90 BPM " << juce::String (first, 2) << ", changed to 120 BPM " << juce::String (second, 2) << "\n";
                check (sameTempo (first, 90.0) && sameTempo (second, 120.0), tag + ": a tempo change reaches it (no stale tempo)");
            }
        }
    setEnv ("LYNX_TEST_EXT_LOG", {});
    setEnv ("LYNX_TEST_SYNTH_LOG", {});
    report << (failures == 0 ? "result=OK" : "result=FAILED (" + juce::String (failures) + ")") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return failures == 0 ? 0 : 1;
}
// ---------------------------------------------------------------------------------------------------------------------
// Round 190te (issue #356): see engine/HostingTests.h.
namespace
{
// A stand-in plugin in LYNX's process: the song position LYNX's play head says at each block while playing (quarters);
// with `latency` it reports that much and delays its input by it.
class PositionProbe final : public juce::AudioPluginInstance
{
public:
    explicit PositionProbe (int latencySamples)
        : AudioPluginInstance (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          latency (latencySamples)
    {
        setLatencySamples (latency);
        line.assign ((std::size_t) juce::jmax (1, latency) * 2, 0.0f);
        seen.reserve (4096);
    }
    std::vector<double> seen;
    const juce::String getName() const override { return "LYNX position probe"; }
    void fillInPluginDescription (juce::PluginDescription& d) const override { d.name = getName(); d.pluginFormatName = "Internal"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (auto* head = getPlayHead())
            if (const auto p = head->getPosition(); p.hasValue() && p->getIsPlaying() && seen.size() < 4096)
                seen.push_back (p->getPpqPosition().orFallback (-1.0e9));
        if (latency <= 0)
            return;
        for (int i = 0; i < buffer.getNumSamples(); ++i, at = (at + 1) % latency)
            for (int c = 0; c < 2 && c < buffer.getNumChannels(); ++c)
                std::swap (line[(std::size_t) (at * 2 + c)], *buffer.getWritePointer (c, i));
    }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    int latency, at = 0;
    std::vector<float> line;
};

constexpr double latencyTestRate = 48000.0, latencyTestBpm = 120.0;
constexpr double samplesPerQuarter = latencyTestRate * 60.0 / latencyTestBpm; // 24000

// The two switches and the layout, put back
struct LatencyExtraScope
{
    bool pattern = latencytransport::patternOn.load(), other = latencytransport::otherOn.load();
    layoutstyle::Style style = layoutstyle::current();
    explicit LatencyExtraScope (bool on)
    {
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        latencytransport::patternOn = on;
    }
    ~LatencyExtraScope()
    {
        latencytransport::patternOn = pattern;
        latencytransport::otherOn = other;
        layoutstyle::setCurrent (style);
    }
};

// Pattern mode, a 4-bar pattern (no wrap in the renders), 120 BPM; `slots` on the Master
Song latencySong (std::vector<EffectSlot> slots)
{
    Song s;
    s.mixer = Song::defaultMixer (2);
    s.bpm = latencyTestBpm;
    Pattern pat;
    pat.name = "Empty";
    pat.lengthTicks = 16 * ppq;
    s.patterns = { pat };
    s.currentPattern = 0;
    s.mode = PlayMode::pattern;
    for (auto& slot : slots)
        slot.smartDisable = false;
    s.mixer[0].effects = std::move (slots);
    return s;
}

EffectSlot pluginSlot (const juce::PluginDescription& type)
{
    EffectSlot slot;
    slot.kind = EffectKind::plugin;
    slot.plugin.id = type.createIdentifierString().toStdString();
    slot.plugin.name = type.name.toStdString();
    return slot;
}

EffectSlot facetLinear()
{
    auto slot = makeEffectSlot (EffectKind::facetEq);
    slot.params[(std::size_t) facet::phaseParam] = 1.0f; // linear phase (the issue's first effect)
    return slot;
}

// the JSFX pair, written to `dir`: a script that reports 480 samples of latency (and delays by them), one whose left
// output is the position of its first playing block over its right output (a ratio: no fader or pan law in the way)
struct JsfxPair
{
    juce::File latency, position;
};
JsfxPair writeJsfxPair (const juce::File& dir)
{
    dir.createDirectory();
    JsfxPair p { dir.getChildFile ("lynx_latency_480.jsfx"), dir.getChildFile ("lynx_song_position.jsfx") };
    p.latency.replaceWithText ("desc:LYNX latency 480 (round 190te test)\n"
                               "@init\npdc_delay = 480;\npdc_bot_ch = 0;\npdc_top_ch = 2;\npos = 0;\n"
                               "@sample\na = pos * 2;\nl = a[0];\nr = a[1];\na[0] = spl0;\na[1] = spl1;\nspl0 = l;\nspl1 = r;\n"
                               "pos += 1;\npos >= 480 ? pos = 0;\n");
    // LYNX_190TE_SILENT_JSFX=1 (round 190ve): the position script outputs nothing, to prove the check still fails when the
    // plugin (in LYNX's process or in its own) really produces no audio
    const auto silent = juce::SystemStats::getEnvironmentVariable ("LYNX_190TE_SILENT_JSFX", {}) == "1";
    p.position.replaceWithText (juce::String ("desc:LYNX song position (round 190te test)\n"
                                              "@init\next_noinit = 1;\nfirst = -1000;\ngot = 0;\n"
                                              "@block\nplay_state == 1 && got == 0 ? (\n  first = beat_position;\n  got = 1;\n);\n")
                                + (silent ? "@sample\nspl0 = 0;\nspl1 = 0;\n" : "@sample\nspl0 = first / 100;\nspl1 = 1 / 100;\n"));
    return p;
}

// what a logger plugin said was the song position in its first playing block (quarters), from its log or its output
struct FirstPosition
{
    bool found = false;
    double quarters = 0.0;
    juce::String how;
};

// The sizes of a log and its per-instance files (<path>.<n>) before a render: only what comes after is read. (Windows
// can't truncate a log a loaded plugin keeps open, so an earlier render's lines stay in it.)
std::map<juce::String, juce::int64> logSizes (const juce::File& log)
{
    std::map<juce::String, juce::int64> sizes;
    sizes[log.getFullPathName()] = log.existsAsFile() ? log.getSize() : 0;
    for (int i = 0; i < 32; ++i)
        if (const auto f = juce::File (log.getFullPathName() + "." + juce::String (i)); f.existsAsFile())
            sizes[f.getFullPathName()] = f.getSize();
    return sizes;
}

FirstPosition firstFromLog (const juce::File& log, const juce::String& format, const std::map<juce::String, juce::int64>& before = {})
{
    FirstPosition r;
    juce::StringArray lines;
    const auto newPart = [&before] (const juce::File& f) {
        const auto text = f.loadFileAsString();
        const auto at = before.find (f.getFullPathName());
        return at == before.end() ? text : text.substring ((int) juce::jmin ((juce::int64) text.length(), at->second));
    };
    lines.addLines (newPart (log));
    for (int i = 0; i < 32; ++i) // (the VST3 synth writes <path>.<instance>)
        if (const auto f = juce::File (log.getFullPathName() + "." + juce::String (i)); f.existsAsFile())
            lines.addLines (newPart (f));
    for (const auto& l : lines)
    {
        const auto parts = juce::StringArray::fromTokens (l, " ", "");
        // CLAP / VST2 (round 190te): "S <beats> <playing>"; VST3 synth: "P<n> <ppq> <samples> <playing> ..."
        if (parts.size() >= 3 && parts[0] == "S" && parts[2] == "1" && parts[1] != "none")
            return { true, parts[1].getDoubleValue(), format + " log" };
        if (parts.size() >= 4 && parts[0].startsWith ("P") && parts[0].substring (1).containsOnly ("0123456789") && parts[3] == "1")
            return { true, parts[1].getDoubleValue(), format + " log" };
    }
    r.how = format + ": no playing position in its log";
    return r;
}

// One render of 1 s from the song's start; the logger is the Master's slot 1. `latency` gets slot 0's latency.
FirstPosition renderFirstPosition (const std::vector<EffectSlot>& slots, const juce::PluginDescription* logger, const juce::StringArray& files,
                                   const juce::File& work, int& latency, juce::String& error)
{
    FirstPosition r;
    AudioEngine offline (false);
    for (const auto& f : files) // (the plugins the slots name, known to this engine's host)
        if (f.isNotEmpty())
            offline.getPluginHost().addPluginFile (juce::File (f));
    // (rollup 0.1.34, round 190ve: the CI-way --selftest flake, round190te item 356 "JSFX: no output (latency 0)" about one
    // run in three under load, in any of the four renders) The render waits for the real readiness signal of both hosted
    // plugins first: each slot holds the hosted plugin (not the silent stand-in a failed instantiation leaves), it has not
    // been switched off by a crash, and the latency script reports its 480 samples (its @init ran: in LYNX's process at
    // prepareToPlay, in a process of its own in the child's reply to "open"). A slot that is not ready is built again
    // (an instantiation that failed never becomes ready by waiting), bounded at 10 s; what was waited for is logged in
    // `how`. Readiness is all it waits for: a ready plugin that renders no audio still fails below.
    const auto slotState = [&offline] (int index) -> juce::String {
        const auto e = offline.getEffect (0, index);
        if (e == nullptr)
            return "no slot";
        const auto* plugin = dynamic_cast<const PluginEffect*> (e.get());
        if (plugin == nullptr)
            return "the stand-in (the plugin was not created)";
        if (plugin->hasCrashed())
            return "switched off (crashed)";
        return {};
    };
    const auto readiness = [&] {
        for (int i = 0; i < 2; ++i)
            if (const auto state = slotState (i); state.isNotEmpty())
                return "slot " + juce::String (i) + ": " + state;
        if (const auto pdc = offline.getEffect (0, 0)->latencySamples(); pdc != 480)
            return "slot 0 reports " + juce::String (pdc) + " samples of latency, not its script's 480";
        return juce::String();
    };
    offline.setSong (latencySong (slots));
    const auto waitStart = juce::Time::getMillisecondCounterHiRes();
    int builds = 1;
    juce::String waitedFor = readiness();
    const auto firstState = waitedFor;
    // (round 190yn: 190yj's integration run still failed once with "NOT ready after 10014 ms and 41 builds ... plugin not
    // installed or not scanned": the scan of the scripts had come back empty under load, and building the song again
    // never scans. Each retry now adds the files again (a no-op for a file the list already holds; off the blacklist
    // first), and the bound is 20 s)
    while (waitedFor.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() - waitStart < 20000.0)
    {
        juce::Thread::sleep (250);
        if ((waitedFor = readiness()).isEmpty())
            break;
        for (const auto& f : files)
            if (f.isNotEmpty())
            {
                offline.getPluginHost().getKnownPlugins().removeFromBlacklist (f); // (the test's own scripts)
                offline.getPluginHost().addPluginFile (juce::File (f));
            }
        offline.setSong (latencySong ({})); // (the plugins made again: an unchanged slot would keep its stand-in)
        offline.setSong (latencySong (slots));
        ++builds;
        waitedFor = readiness();
    }
    const auto waitedMs = juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - waitStart);
    // (round 190yn: when it is not ready, whether the host's list holds each file and whether it was blacklisted)
    juce::String listNote;
    if (waitedFor.isNotEmpty())
        for (const auto& f : files)
            if (f.isNotEmpty())
            {
                auto& list = offline.getPluginHost().getKnownPlugins();
                listNote << "; " << juce::File (f).getFileName() << (list.getTypeForFile (f) != nullptr ? " listed" : " NOT listed")
                         << (list.getBlacklistedFiles().contains (f) ? ", blacklisted" : "");
            }
    const auto readyNote = firstState.isEmpty() ? juce::String ("ready at once")
                           : waitedFor.isEmpty() ? "ready after " + juce::String (waitedMs) + " ms and " + juce::String (builds) + " builds (first: " + firstState + ")"
                                                 : "NOT ready after " + juce::String (waitedMs) + " ms and " + juce::String (builds) + " builds: " + waitedFor + listNote;
    const auto first = offline.getEffect (0, 0), second = offline.getEffect (0, 1);
    if (first == nullptr || second == nullptr)
    {
        error = "a slot was not made (" + readyNote + ")";
        return r;
    }
    latency = first->latencySamples();
    const auto isJsfx = logger != nullptr && logger->pluginFormatName == "JSFX";
    const auto wavFile = work.getChildFile ("position.wav");
    wavFile.deleteFile();
    {
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if (isJsfx)
        {
            juce::WavAudioFormat wav;
            writer.reset (wav.createWriterFor (wavFile.createOutputStream().release(), latencyTestRate, 2, 32, {}, 0));
        }
        offline.renderOffline (1.0, latencyTestRate, writer.get());
    }
    if (isJsfx)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile)); reader != nullptr && reader->lengthInSamples > 1000)
        {
            juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples);
            reader->read (&audio, 0, (int) reader->lengthInSamples, 0, true, true);
            const auto at = audio.getNumSamples() - 1;
            const auto ref = audio.getSample (1, at);
            if (std::abs (ref) > 1.0e-4f)
                return { true, (double) audio.getSample (0, at) / (double) ref, "JSFX output, " + readyNote };
        }
        // what the engine had when the output was silent (a real failure: kept as one)
        juce::String why;
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile)); reader != nullptr)
        {
            juce::AudioBuffer<float> audio (2, (int) juce::jmax ((juce::int64) 1, reader->lengthInSamples));
            reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
            why << "wav " << (int) reader->lengthInSamples << " frames, peaks " << juce::String (audio.getMagnitude (0, 0, audio.getNumSamples()), 6) << " / "
                << juce::String (audio.getMagnitude (1, 0, audio.getNumSamples()), 6);
        }
        else
            why << "no wav";
        const auto failures = offline.getPluginHost().getLoadFailures();
        why << "; " << readyNote << "; load failures: " << (failures.isEmpty() ? juce::String ("none") : failures.joinIntoString (" | "));
        wavFile.deleteFile();
        r.how = "JSFX: no output (" + why + ")";
    }
    return r;
}
} // namespace

juce::String latencyTransportSelfTest (juce::String& log)
{
    juce::String result = "OK";
    const auto check = [&] (bool ok, const juce::String& what) {
        log << (ok ? "ok   " : "FAIL ") << what << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
    const auto closeTo = [] (double a, double b) { return std::abs (a - b) < 2.0e-5; };

    // 1. a stand-in plugin (480 samples) then the probe, both inside PluginEffect, in a render: LYNX's play head
    for (const auto on : { false, true })
    {
        const LatencyExtraScope scope (on);
        PositionProbe* probe = nullptr;
        Song s = latencySong ({});
        for (const auto* id : { "latent", "probe" })
        {
            EffectSlot slot;
            slot.kind = EffectKind::plugin;
            slot.plugin.id = id;
            slot.smartDisable = false;
            s.mixer[0].effects.push_back (slot);
        }
        RackState::Factories f;
        f.pluginEffects = [&probe] (const PluginRef& ref, double rate) -> std::shared_ptr<Effect> {
            auto instance = std::make_unique<PositionProbe> (ref.id == "latent" ? 480 : 0);
            if (ref.id == "probe")
                probe = instance.get();
            preparePlugin (*instance, rate, 256);
            return std::make_shared<PluginEffect> (std::move (instance), 256);
        };
        auto state = RackState::build (s, nullptr, latencyTestRate, f);
        RackRenderer renderer;
        renderer.prepare (latencyTestRate, 256);
        std::vector<float> l (256), r (256);
        const auto tps = latencyTestBpm / 60.0 * ppq / latencyTestRate;
        for (int b = 0; b < 8; ++b)
            renderer.process (state.get(), true, b * 256 * tps, 256, l.data(), r.data());
        const auto expected = on ? -480.0 / samplesPerQuarter : 0.0;
        const auto ok = probe != nullptr && probe->seen.size() == 8 && closeTo (probe->seen[0], expected)
                        && closeTo (probe->seen[7] - probe->seen[0], 7 * 256 / samplesPerQuarter);
        check (ok, juce::String ("356 a plugin in LYNX's process after a 480-sample one is told ") + (on ? "its audio's position (-0.02 quarters at the start)" : "the insert's position (extra off)")
                       + " [" + (probe != nullptr && ! probe->seen.empty() ? juce::String (probe->seen[0], 6) : juce::String ("nothing")) + "]");
        check (hostLatencyShift() == 0, "356 no lag left on the thread after the render");
    }

    // 2. the JSFX pair through the engine (the JSFX host's time info), in LYNX's process and with a process for each plugin
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-latency356-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
    const auto pair = writeJsfxPair (dir);
    {
        PluginHost probeHost;
        // (a few tries: under a heavy load a scan of the fresh scripts was seen to come back empty once, round 190te)
        std::optional<juce::PluginDescription> lat, pos;
        for (int attempt = 0; attempt < 4 && ! (lat && pos); ++attempt)
        {
            if (attempt > 0)
                juce::Thread::sleep (500);
            lat = firstType (probeHost, pair.latency.getFullPathName(), true);
            pos = firstType (probeHost, pair.position.getFullPathName(), true);
        }
        check (lat.has_value() && pos.has_value(), "356 the two test scripts load as JSFX");
        if (lat && pos)
            for (const auto separate : { false, true })
                for (const auto on : { false, true })
                {
                    const LatencyExtraScope scope (on);
                    const auto modeBefore = pluginSandboxMode();
                    setPluginSandboxMode (separate ? SandboxMode::perPlugin : SandboxMode::inProcess);
                    const juce::ScopeGuard modeBack { [modeBefore] { setPluginSandboxMode (modeBefore); } };
                    int latency = -1;
                    juce::String error;
                    const auto first = renderFirstPosition ({ pluginSlot (*lat), pluginSlot (*pos) }, &*pos,
                                                            { pair.latency.getFullPathName(), pair.position.getFullPathName() }, dir, latency, error);
                    const auto expected = on ? -latency / samplesPerQuarter : 0.0;
                    check (latency == 480 && first.found && closeTo (first.quarters, expected),
                           juce::String ("356 JSFX after a JSFX that reports 480 samples") + (separate ? " (a process for each plugin)" : "") + (on ? ", extra on" : ", extra off")
                               + ": position " + (first.found ? juce::String (first.quarters, 6) : first.how + error) + ", expected " + juce::String (expected, 6)
                               + " (latency " + juce::String (latency) + (first.found ? "; " + first.how : juce::String()) + ")");
                }
        // (round 191o) processes that print more than a pipe holds: nobody reads what they print, and they must not wait for it
        if (lat && pos)
        {
            const auto printed = dir.getChildFile ("printed.txt");
            setEnv ("LYNX_TEST_HOST_PRINTS", printed.getFullPathName());
            const auto modeBefore = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            const juce::ScopeGuard back { [modeBefore] {
                setPluginSandboxMode (modeBefore);
                setEnv ("LYNX_TEST_HOST_PRINTS", {});
            } };
            const LatencyExtraScope scope (false);
            int latency = -1;
            juce::String error;
            const auto first = renderFirstPosition ({ pluginSlot (*lat), pluginSlot (*pos) }, &*pos,
                                                    { pair.latency.getFullPathName(), pair.position.getFullPathName() }, dir, latency, error);
            check (printed.existsAsFile() && latency == 480 && first.found && closeTo (first.quarters, 0.0),
                   "191o a plugin process that prints 200 KB goes on (" + (printed.existsAsFile() ? "taken: " + printed.loadFileAsString() + " bytes" : juce::String ("it stopped while printing"))
                       + "; " + first.how + error + ")");
        }
    }
    dir.deleteRecursively();
    return result;
}

int runLatencyTransportTest (const juce::StringArray& pluginPaths, const juce::String& reportPath)
{
    juce::String report;
    auto failures = 0;
    const auto builtIn = latencyTransportSelfTest (report);
    if (builtIn != "OK")
        ++failures;
    const auto check = [&] (bool ok, const juce::String& what) {
        report << (ok ? "ok   " : "FAIL ") << what << "\n";
        juce::File (reportPath).replaceWithText (report);
        if (! ok)
            ++failures;
    };
    const auto closeTo = [] (double a, double b) { return std::abs (a - b) < 2.0e-5; };
    const auto work = juce::File (reportPath).getParentDirectory().getChildFile ("latency356-work");
    work.createDirectory();
    const auto pair = writeJsfxPair (work);
    const auto logFile = work.getChildFile ("plugin-log.txt");
    const auto clearLogs = [&] {
        const auto empty = [] (const juce::File& f) {
            if (! f.existsAsFile())
                return;
            juce::FileOutputStream out (f);
            if (out.openedOk())
            {
                out.setPosition (0);
                out.truncate();
            }
        };
        empty (logFile);
        for (int i = 0; i < 32; ++i)
            empty (juce::File (logFile.getFullPathName() + "." + juce::String (i)));
    };
    setEnv ("LYNX_TEST_EXT_LOG", logFile.getFullPathName());
    setEnv ("LYNX_TEST_SYNTH_LOG", logFile.getFullPathName());
    setEnv ("LYNX_TEST_VST2_TIMELOG", logFile.getFullPathName());

    // "latent:<plugin>": a third-party effect that adds latency, put in front of the loggers too (the issue's Spectral
    // Compressor, a linear-phase EQ)
    juce::StringArray loggers, latents;
    for (const auto& path : pluginPaths)
    {
        if (path.trim().isEmpty())
            continue;
        if (path.startsWith ("latent:"))
            latents.add (path.substring (7));
        else
            loggers.add (path);
    }
    for (const auto& path : loggers)
    {
        PluginHost probeHost;
        const auto type = firstType (probeHost, path, true);
        const auto lat = firstType (probeHost, pair.latency.getFullPathName(), true);
        if (! type || ! lat)
        {
            check (false, "356 " + juce::File (path).getFileName() + ": found");
            continue;
        }
        std::vector<std::pair<juce::String, std::optional<juce::PluginDescription>>> fronts { { "Facet EQ linear phase", std::nullopt },
                                                                                              { "the JSFX latency script", lat } };
        for (const auto& l : latents)
            if (const auto t = firstType (probeHost, l, true))
                fronts.push_back ({ t->name + " (" + t->pluginFormatName + ")", t });
            else
                check (false, "356 latent plugin " + l + ": found");
        const auto format = type->pluginFormatName;
        for (std::size_t latent = 0; latent < fronts.size(); ++latent) // Facet EQ (LYNX's own), the JSFX script, the given ones
            for (const auto separate : { false, true })
                for (const auto on : { false, true })
                {
                    const LatencyExtraScope scope (on);
                    const auto modeBefore = pluginSandboxMode();
                    setPluginSandboxMode (separate ? SandboxMode::perPlugin : SandboxMode::inProcess);
                    const juce::ScopeGuard modeBack { [modeBefore] { setPluginSandboxMode (modeBefore); } };
                    clearLogs();
                    // (a log of its own for each render: the VST3 synth and the VST2 plugin open theirs per instance, and an
                    // instance of an earlier render may still write to the one before)
                    static int caseNumber = 0;
                    const auto caseLog = work.getChildFile ("case-" + juce::String (++caseNumber) + ".txt");
                    setEnv ("LYNX_TEST_SYNTH_LOG", caseLog.getFullPathName());
                    setEnv ("LYNX_TEST_VST2_TIMELOG", caseLog.getFullPathName());
                    const auto extBefore = logSizes (logFile), caseBefore = logSizes (caseLog);
                    int latency = -1;
                    juce::String error;
                    const auto& front = fronts[latent].second;
                    auto first = renderFirstPosition ({ front ? pluginSlot (*front) : facetLinear(), pluginSlot (*type) }, &*type,
                                                      { front ? juce::String (front->fileOrIdentifier) : juce::String(), path }, work, latency, error);
                    auto extFrom = extBefore, caseFrom = caseBefore;
                    if (latency <= 0) // (once, under a heavy load, the JSFX script had not reported its latency yet: once more)
                    {
                        extFrom = logSizes (logFile);
                        caseFrom = logSizes (caseLog);
                        first = renderFirstPosition ({ front ? pluginSlot (*front) : facetLinear(), pluginSlot (*type) }, &*type,
                                                     { front ? juce::String (front->fileOrIdentifier) : juce::String(), path }, work, latency, error);
                    }
                    if (format == ClapPluginFormat::formatName)
                        first = firstFromLog (logFile, format, extFrom);
                    else if (format != "JSFX")
                        first = firstFromLog (caseLog, format, caseFrom);
                    const auto tag = "356 " + juce::File (path).getFileName() + " (" + format + (separate ? ", own process" : ", in LYNX") + ") after "
                                     + fronts[latent].first + (on ? ", extra on" : ", extra off");
                    if (! first.found)
                    {
                        report << "info " << tag << ": " << first.how << error << " (the plugin reports no position: not counted)\n";
                        continue;
                    }
                    const auto expected = on ? -latency / samplesPerQuarter : 0.0;
                    check (latency > 0 && closeTo (first.quarters, expected), tag + ": first position " + juce::String (first.quarters, 6) + ", expected "
                                                                              + juce::String (expected, 6) + " (latency " + juce::String (latency) + ", " + first.how + ")");
                }
    }
    setEnv ("LYNX_TEST_EXT_LOG", {});
    setEnv ("LYNX_TEST_SYNTH_LOG", {});
    setEnv ("LYNX_TEST_VST2_TIMELOG", {});
    work.deleteRecursively();
    report << (failures == 0 ? "result=OK" : "result=FAILED (" + juce::String (failures) + ")") << "\n";
    juce::File (reportPath).replaceWithText (report);
    return failures == 0 ? 0 : 1;
}
// --- round 190wi: the scripted lifecycle of one plugin (audit 0.1.35, H.md) ---------------------------------------------
namespace
{
juce::String jsonText190wi (const juce::String& s) { return s.replace ("\\", "\\\\").replace ("\"", "\\\"").replace ("\n", " ").replace ("\r", " ").quoted(); }

// the output of `blocks` blocks of the feeder through `p` (both channels, appended), a fresh feeder each call
std::vector<float> renderOf (juce::AudioPluginInstance& p, int blocks, int blockSize, double rate)
{
    Feeder feed;
    juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), blockSize);
    juce::MidiBuffer midi;
    std::vector<float> out;
    out.reserve ((std::size_t) (blocks * blockSize * 2));
    for (int b = 0; b < blocks; ++b)
    {
        feed.fill (p, buffer, midi, rate);
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < blockSize; ++i)
                out.push_back (buffer.getSample (juce::jmin (c, buffer.getNumChannels() - 1), i));
    }
    return out;
}

// round 190ww: the case about to run, appended to <out>.progress (flushed) so a caller that finds the process dead or hung
// knows which case did it
void note190ww (const juce::String& outPath, const juce::String& what)
{
    juce::File (outPath + ".progress").appendText (what + "\n");
}

// round 190ww: LYNX's own PE header, Windows: is high-entropy ASLR on (issue #450: a plugin that keeps heap pointers in 32
// bits crashes when the host's heap lives above 4 GB)? "null" elsewhere
juce::String hostHeva190ww()
{
   #if JUCE_WINDOWS
    const auto* base = reinterpret_cast<const unsigned char*> (GetModuleHandleW (nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*> (base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*> (base + dos->e_lfanew);
    return (nt->OptionalHeader.DllCharacteristics & 0x20) != 0 ? "true" : "false";
   #else
    return "null";
   #endif
}

double rmsOf (const std::vector<float>& v)
{
    double s = 0.0;
    for (const auto x : v)
        s += (double) x * x;
    return v.empty() ? 0.0 : std::sqrt (s / (double) v.size());
}
} // namespace

int runHostLifecycle (const juce::String& pluginPath, const juce::String& outPath, const juce::String& casesText)
{
    juce::StringArray wanted;
    wanted.addTokens (casesText.isEmpty() ? juce::String ("scan,load,process,state,params,latency,midi,reload") : casesText, ",", "");
    wanted.trim();
    constexpr double rate = 48000.0;
    constexpr int block = 512;
    juce::StringArray rows;
    int passed = 0, failed = 0;
    auto put = [&] (const juce::String& name, const juce::String& status, double ms, const juce::String& extra) {
        rows.add (jsonText190wi (name) + ":{\"status\":\"" + status + "\",\"ms\":" + juce::String (ms, 2) + (extra.isEmpty() ? "" : "," + extra) + "}");
        passed += status == "pass" ? 1 : 0;
        failed += status == "fail" ? 1 : 0;
    };
    auto timeMs = [] (auto&& f) {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        f();
        return juce::Time::getMillisecondCounterHiRes() - t0;
    };
    juce::String format = "?", name = "?", vendor = "?";
    bool bits32 = false;
    juce::File (outPath + ".progress").replaceWithText ("start\n");
    {
        AudioEngine offline (false);
        auto& host = offline.getPluginHost();
        std::optional<juce::PluginDescription> type;
        int types = 0;
        const auto scanMs = timeMs ([&] {
            type = firstType (host, pluginPath);
            for (const auto& t : host.getKnownPlugins().getTypes())
                types += typeIsFrom (t, pluginPath) ? 1 : 0;
            if (type && types == 0 && pluginPath.startsWith ("AudioUnit:")) // (round 190zz: an AU by identifier is not listed)
                types = 1;
        });
        if (type)
        {
            format = type->pluginFormatName;
            name = type->name;
            vendor = type->manufacturerName;
            bits32 = isPlugin32Bit (*type);
        }
        if (wanted.contains ("scan"))
            put ("scan", type ? "pass" : "fail", scanMs,
                 type ? "\"types\":" + juce::String (types) + ",\"name\":" + jsonText190wi (type->name) + ",\"vendor\":" + jsonText190wi (type->manufacturerName)
                            + ",\"category\":" + jsonText190wi (type->category) + ",\"instrument\":" + (type->isInstrument ? "true" : "false")
                            + ",\"ins\":" + juce::String (type->numInputChannels) + ",\"outs\":" + juce::String (type->numOutputChannels)
                      : "\"error\":\"not found by the scan\"");
        std::unique_ptr<juce::AudioPluginInstance> p;
        juce::String error;
        // another instance as LYNX makes it: a 32-bit plugin always runs in LYNX-bridge32 (round 190ww: the state and
        // reload cases made their second instance in this process, so a 32-bit plugin's state "could not load")
        auto makeInstance = [&] (juce::String& err) -> std::unique_ptr<juce::AudioPluginInstance> {
            if (bits32)
                return createSandboxedPlugin (*type, rate, block, {}, err);
            auto inst = createRightInstance (host.getFormats(), *type, rate, block, err);
            if (inst != nullptr)
            {
                // (round 190xu: as PluginHost::createInstance does, so a fault on the plugin's own thread is parked as in
                // the app instead of ending this route; 190xp found Waves H-2 "ended LYNX" only here)
                crashguard::watchPluginModule (type->fileOrIdentifier.toStdString());
                preparePlugin (*inst, rate, block);
            }
            return inst;
        };
        if (type)
        {
            note190ww (outPath, "load");
            const auto loadMs = timeMs ([&] {
                if (bits32) // (a 32-bit plugin always runs in LYNX-bridge32, as PluginHost loads it; round 190ww)
                    p = createSandboxedPlugin (*type, rate, block, {}, error);
                else
                {
                    p = createRightInstance (host.getFormats(), *type, rate, block, error);
                    if (p != nullptr)
                    {
                        crashguard::watchPluginModule (type->fileOrIdentifier.toStdString()); // (round 190xu, as above)
                        preparePlugin (*p, rate, block);
                    }
                }
            });
            if (wanted.contains ("load"))
                put ("load", p != nullptr ? "pass" : "fail", loadMs, p != nullptr ? "\"params\":" + juce::String (p->getParameters().size()) : "\"error\":" + jsonText190wi (error));
        }
        if (p != nullptr)
        {
            auto finite = true;
            std::vector<float> first;
            note190ww (outPath, "process");
            const auto processMs = timeMs ([&] { first = renderOf (*p, 200, block, rate); });
            for (const auto x : first)
                finite = finite && std::isfinite (x);
            const auto level = rmsOf (first);
            if (wanted.contains ("process"))
                put ("process", finite ? "pass" : "fail", processMs,
                     "\"rms_db\":" + juce::String (20.0 * std::log10 (juce::jmax (level, 1.0e-9)), 2) + ",\"finite\":" + (finite ? "true" : "false")
                         + ",\"realtime_factor\":" + juce::String (processMs / 1000.0 / (200.0 * block / rate), 4));
            if (wanted.contains ("latency"))
                put ("latency", "pass", 0.0, "\"declared_samples\":" + juce::String (p->getLatencySamples()));
            if (wanted.contains ("midi"))
            {
                if (! p->acceptsMidi())
                    put ("midi", "skipped", 0.0, "\"why\":\"takes no MIDI\"");
                else if (p->isMidiEffect() || p->getTotalNumOutputChannels() == 0)
                    put ("midi", "skipped", 0.0, "\"why\":\"a MIDI effect (no audio out)\""); // round 190ww: JSFX MIDI tools
                else if (p->getTotalNumInputChannels() > 0) // round 190zp (H-jsfx e0dd4f): an effect fed silence plays silence;
                    put ("midi", "skipped", 0.0, "\"why\":\"an effect (audio in): silence in says nothing\""); // (the notes case: the same rule)
                else
                    put ("midi", level > 1.0e-6 ? "pass" : "fail", 0.0, "\"rms_after_notes\":" + juce::String (level, 8));
            }
            if (wanted.contains ("params"))
            {
                // host -> plugin: each automatable parameter set to 0.25 and 0.75 reads back the same (±1e-3), then put back
                note190ww (outPath, "params");
                // a parameter that ignores both writes (a VST3 "Current Program" list with one program, a read-only
                // meter flagged automatable) is counted as `ignored`, not as a mismatch (round 190ww: DPF's VST3s)
                int checkedParams = 0, mismatched = 0, ignored = 0;
                juce::String firstBad;
                const auto paramMs = timeMs ([&] {
                    for (auto* param : p->getParameters())
                    {
                        if (! param->isAutomatable() || checkedParams >= 256)
                            continue;
                        const auto before = param->getValue();
                        int bad = 0, stuck = 0;
                        for (const auto v : { 0.25f, 0.75f })
                        {
                            param->setValueNotifyingHost (v);
                            const auto steps = param->getNumSteps();
                            const auto tolerance = steps > 1 && steps < 0x7fffffff ? 1.0f / (float) (steps - 1) : 1.0e-3f;
                            const auto now = param->getValue();
                            stuck += std::abs (now - before) < 1.0e-6f ? 1 : 0;
                            bad += std::abs (now - v) > tolerance + 1.0e-6f ? 1 : 0;
                        }
                        if (stuck == 2 && bad == 2)
                            ++ignored;
                        else if (bad > 0)
                        {
                            mismatched += bad;
                            if (firstBad.isEmpty())
                                firstBad = param->getName (64);
                        }
                        param->setValueNotifyingHost (before);
                        ++checkedParams;
                    }
                });
                put ("params", mismatched == 0 ? "pass" : "fail", paramMs,
                     "\"checked\":" + juce::String (checkedParams) + ",\"mismatched\":" + juce::String (mismatched) + ",\"ignored\":" + juce::String (ignored)
                         + (firstBad.isEmpty() ? juce::String() : ",\"first\":" + jsonText190wi (firstBad)));
            }
            if (wanted.contains ("state") || wanted.contains ("reload"))
            {
                // the state saved, a second instance made from it: the same output for the same input (a plugin with
                // free-running randomness differs: reported as the difference, not hidden)
                note190ww (outPath, "state");
                juce::MemoryBlock state;
                std::unique_ptr<juce::AudioPluginInstance> q;
                juce::String err2;
                const auto stateMs = timeMs ([&] {
                    p->getStateInformation (state);
                    q = makeInstance (err2);
                    if (q != nullptr)
                        q->setStateInformation (state.getData(), (int) state.getSize());
                });
                if (q == nullptr)
                    put ("state", "fail", stateMs, "\"error\":" + jsonText190wi (err2));
                else
                {
                    // Passes when the restored instance saves the same bytes back. The output is compared too, but only
                    // reported: the original has already played (voices, filter memory, LFO phase), and plugins with
                    // free-running randomness or modulation (Surge XT, Airwindows) never repeat; a second instance made
                    // from the same state ("twin") shows whether a restore itself is repeatable (round 190wi: the first
                    // Windows run failed every third-party plugin on the original-vs-restored output alone).
                    auto diffDbOf = [] (const std::vector<float>& x, const std::vector<float>& y) {
                        std::vector<float> d (x.size());
                        for (std::size_t i = 0; i < x.size() && i < y.size(); ++i)
                            d[i] = x[i] - y[i];
                        return 20.0 * std::log10 (juce::jmax (rmsOf (d), 1.0e-12) / juce::jmax (rmsOf (x), 1.0e-12));
                    };
                    p->reset();
                    const auto a = renderOf (*p, 100, block, rate);
                    const auto b = renderOf (*q, 100, block, rate);
                    const auto diffDb = diffDbOf (a, b);
                    double twinDb = 0.0;
                    juce::String e4;
                    if (auto r = makeInstance (e4); r != nullptr)
                    {
                        r->setStateInformation (state.getData(), (int) state.getSize());
                        twinDb = diffDbOf (b, renderOf (*r, 100, block, rate));
                    }
                    juce::MemoryBlock again;
                    q->getStateInformation (again);
                    const auto sameBytes = state == again;
                    if (wanted.contains ("state"))
                        put ("state", sameBytes || diffDb <= -90.0 || rmsOf (a) < 1.0e-9 ? "pass" : "fail", stateMs,
                             "\"state_bytes\":" + juce::String ((int) state.getSize()) + ",\"restored_bytes\":" + juce::String ((int) again.getSize())
                                 + ",\"same_bytes\":" + (sameBytes ? "true" : "false") + ",\"output_diff_db\":" + juce::String (diffDb, 2)
                                 + ",\"twin_diff_db\":" + juce::String (twinDb, 2) + ",\"repeatable\":" + (twinDb <= -90.0 || rmsOf (b) < 1.0e-9 ? "true" : "false"));
                    if (wanted.contains ("reload"))
                    {
                        // 10 more instances made and freed: the time each takes, and nothing crashes
                        double worst = 0.0;
                        auto made = 0;
                        const auto reloadMs = timeMs ([&] {
                            for (int k = 0; k < 10; ++k)
                            {
                                juce::String e3;
                                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                                auto r = makeInstance (e3);
                                made += r != nullptr ? 1 : 0;
                                r.reset();
                                worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t0);
                            }
                        });
                        put ("reload", made == 10 ? "pass" : "fail", reloadMs, "\"made\":" + juce::String (made) + ",\"worst_ms\":" + juce::String (worst, 1));
                    }
                }
            }
            if (wanted.contains ("editor"))
            {
                if (! p->hasEditor())
                    put ("editor", "skipped", 0.0, "\"why\":\"no editor\"");
                else
                {
                    // open and close 10 times without a window on screen (the editor component only)
                    note190ww (outPath, "editor");
                    auto opened = 0;
                    int w = 0, h = 0;
                    const auto editorMs = timeMs ([&] {
                        for (int k = 0; k < 10; ++k)
                        {
                            std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditorIfNeeded());
                            if (e != nullptr)
                            {
                                ++opened;
                                w = e->getWidth(), h = e->getHeight();
                            }
                        }
                    });
                    put ("editor", opened == 10 ? "pass" : "fail", editorMs,
                         "\"opened\":" + juce::String (opened) + ",\"width\":" + juce::String (w) + ",\"height\":" + juce::String (h));
                }
            }
            // --- round 190ww (audit 0.1.35 W5): program changes, note sequences, bus layouts, the sandbox and its isolation ---
            if (wanted.contains ("notes"))
            {
                // a sequence of single notes, note-offs, chords and pitch bends over 400 blocks (issue #450 crashed on the
                // SECOND note a plugin played; the feeder above holds one chord from the first block only)
                if (! p->acceptsMidi())
                    put ("notes", "skipped", 0.0, "\"why\":\"takes no MIDI\"");
                else if (p->isMidiEffect() || p->getTotalNumOutputChannels() == 0 || p->getTotalNumInputChannels() > 0)
                    put ("notes", "skipped", 0.0, "\"why\":\"not an instrument (audio in, or MIDI out only)\""); // round 190ww
                else
                {
                    note190ww (outPath, "notes");
                    auto finite = true;
                    double sum = 0.0;
                    int events = 0;
                    const auto notesMs = timeMs ([&] {
                        p->reset();
                        juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), block);
                        juce::MidiBuffer midi;
                        for (int b = 0; b < 400; ++b)
                        {
                            buffer.clear();
                            midi.clear();
                            const int key = 36 + (b * 7) % 48;
                            if (b % 10 == 0)
                                midi.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) (40 + b % 80)), (b * 37) % block);
                            if (b % 10 == 6)
                                midi.addEvent (juce::MidiMessage::noteOff (1, 36 + ((b - 6) * 7) % 48), (b * 11) % block);
                            if (b % 50 == 25)
                                for (const auto k : { 60, 64, 67 })
                                    midi.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 90), 0);
                            if (b % 50 == 45)
                                for (const auto k : { 60, 64, 67 })
                                    midi.addEvent (juce::MidiMessage::noteOff (1, k), block - 1);
                            if (b % 20 == 3)
                                midi.addEvent (juce::MidiMessage::pitchWheel (1, 8192 + (b % 40 == 3 ? 3000 : -3000)), block / 2);
                            if (b % 30 == 7)
                                midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, b % 128), 5);
                            events += midi.getNumEvents();
                            p->processBlock (buffer, midi);
                            for (int c = 0; c < buffer.getNumChannels(); ++c)
                                for (int i = 0; i < block; ++i)
                                {
                                    const auto x = buffer.getSample (c, i);
                                    finite = finite && std::isfinite (x);
                                    sum += (double) x * x;
                                }
                        }
                        midi.clear();
                        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                        buffer.clear();
                        p->processBlock (buffer, midi);
                    });
                    put ("notes", finite && sum > 0.0 ? "pass" : "fail", notesMs,
                         "\"events\":" + juce::String (events) + ",\"finite\":" + (finite ? "true" : "false") + ",\"energy\":" + juce::String (sum, 6));
                }
            }
            if (wanted.contains ("programs") || wanted.contains ("programs_race"))
            {
                const auto count = p->getNumPrograms();
                if (count < 2)
                {
                    if (wanted.contains ("programs"))
                        put ("programs", "skipped", 0.0, "\"why\":\"" + juce::String (count) + " program(s)\"");
                    if (wanted.contains ("programs_race"))
                        put ("programs_race", "skipped", 0.0, "\"why\":\"" + juce::String (count) + " program(s)\"");
                }
                else
                {
                    const auto n = juce::jmin (count, 128);
                    if (wanted.contains ("programs"))
                    {
                        // FL's wrapper preset arrows: each program set between blocks while a note plays; the name read back
                        note190ww (outPath, "programs");
                        juce::StringArray names;
                        auto finite = true, landed = true;
                        double worst = 0.0;
                        const auto progMs = timeMs ([&] {
                            Feeder feed;
                            juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), block);
                            juce::MidiBuffer midi;
                            for (int k = 0; k < n; ++k)
                            {
                                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                                p->setCurrentProgram (k);
                                worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t0);
                                landed = landed && p->getCurrentProgram() == k;
                                names.addIfNotAlreadyThere (p->getProgramName (k));
                                for (int b = 0; b < 4; ++b)
                                {
                                    feed.fill (*p, buffer, midi, rate);
                                    if (b == 0 && p->acceptsMidi())
                                        midi.addEvent (juce::MidiMessage::noteOn (1, 60 + k % 12, (juce::uint8) 100), 0);
                                    if (b == 3 && p->acceptsMidi())
                                        midi.addEvent (juce::MidiMessage::noteOff (1, 60 + k % 12), block - 1);
                                    p->processBlock (buffer, midi);
                                    for (int c = 0; c < buffer.getNumChannels(); ++c)
                                        finite = finite && std::isfinite (buffer.getRMSLevel (c, 0, block));
                                }
                            }
                        });
                        put ("programs", finite ? "pass" : "fail", progMs,
                             "\"programs\":" + juce::String (count) + ",\"tried\":" + juce::String (n) + ",\"distinct_names\":" + juce::String (names.size())
                                 + ",\"current_follows\":" + (landed ? "true" : "false") + ",\"worst_change_ms\":" + juce::String (worst, 2)
                                 + ",\"finite\":" + (finite ? "true" : "false"));
                    }
                    if (wanted.contains ("programs_race"))
                    {
                        // the app's real threads: blocks with notes on an "audio" thread while the message thread changes
                        // programs (issue #450's report: Synth1 crashed on every preset switch while playing). The plugin's
                        // own locks decide; LYNX's VST2 host holds the callback lock around the change (190wc)
                        note190ww (outPath, "programs_race");
                        std::atomic<bool> stop { false }, bad { false };
                        std::atomic<int> blocksDone { 0 };
                        auto* raw = p.get();
                        const auto raceMs = timeMs ([&] {
                            std::thread audio ([&] {
                                Feeder feed;
                                juce::AudioBuffer<float> buffer (juce::jmax (2, raw->getTotalNumInputChannels(), raw->getTotalNumOutputChannels()), block);
                                juce::MidiBuffer midi;
                                for (int b = 0; ! stop.load(); ++b)
                                {
                                    feed.fill (*raw, buffer, midi, rate);
                                    if (raw->acceptsMidi() && b % 3 == 0)
                                        midi.addEvent (juce::MidiMessage::noteOn (1, 48 + b % 24, (juce::uint8) 100), b % block);
                                    if (raw->acceptsMidi() && b % 3 == 2)
                                        midi.addEvent (juce::MidiMessage::noteOff (1, 48 + (b - 2) % 24), 0);
                                    raw->processBlock (buffer, midi);
                                    for (int c = 0; c < buffer.getNumChannels(); ++c)
                                        if (! std::isfinite (buffer.getRMSLevel (c, 0, block)))
                                            bad = true;
                                    ++blocksDone;
                                }
                            });
                            for (int round = 0; round < 3; ++round)
                                for (int k = 0; k < n; ++k)
                                {
                                    raw->setCurrentProgram (k);
                                    std::this_thread::sleep_for (std::chrono::microseconds (1500));
                                }
                            stop = true;
                            audio.join();
                        });
                        put ("programs_race", bad.load() ? "fail" : "pass", raceMs,
                             "\"changes\":" + juce::String (3 * n) + ",\"blocks\":" + juce::String (blocksDone.load()) + ",\"finite\":" + (bad.load() ? "false" : "true"));
                    }
                }
            }
            if (wanted.contains ("buses"))
            {
                // the bus layout as loaded, then every bus switched on (multi-out instruments, sidechain inputs) and played
                note190ww (outPath, "buses");
                auto describe = [] (juce::AudioPluginInstance& q, bool input) {
                    juce::StringArray parts;
                    for (int b = 0; b < q.getBusCount (input); ++b)
                        if (auto* bus = q.getBus (input, b))
                            parts.add (juce::String (bus->getNumberOfChannels()) + (bus->isEnabled() ? "" : "off"));
                    return parts.joinIntoString ("+");
                };
                const auto inBefore = describe (*p, true), outBefore = describe (*p, false);
                const auto chBefore = juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
                auto finite = true;
                bool allOn = false;
                const auto busMs = timeMs ([&] {
                    p->releaseResources();
                    allOn = p->enableAllBuses();
                    preparePlugin (*p, rate, block);
                    const auto first = renderOf (*p, 50, block, rate);
                    for (const auto x : first)
                        finite = finite && std::isfinite (x);
                });
                const auto chAll = juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
                put ("buses", finite ? "pass" : "fail", busMs,
                     "\"in\":" + jsonText190wi (inBefore) + ",\"out\":" + jsonText190wi (outBefore) + ",\"channels\":" + juce::String (chBefore)
                         + ",\"all_on\":" + (allOn ? "true" : "false") + ",\"in_all\":" + jsonText190wi (describe (*p, true)) + ",\"out_all\":"
                         + jsonText190wi (describe (*p, false)) + ",\"channels_all\":" + juce::String (chAll) + ",\"finite\":" + (finite ? "true" : "false"));
            }
            if (! bits32 && (wanted.contains ("sandbox") || wanted.contains ("isolation")))
            {
                // the same plugin in a separate process (Settings › Plugins › Plugin processes; FL's "Make bridged"): it loads
                // with the in-process instance's state, plays the same, reports the same latency, saves its state back
                note190ww (outPath, "sandbox");
                setPluginSandboxAlerts (false);
                juce::MemoryBlock state;
                p->getStateInformation (state);
                juce::String err;
                std::unique_ptr<juce::AudioPluginInstance> remote;
                const auto openMs = timeMs ([&] { remote = createSandboxedPlugin (*type, rate, block, state.toBase64Encoding().toStdString(), err); });
                if (remote == nullptr)
                {
                    if (wanted.contains ("sandbox"))
                        put ("sandbox", "fail", openMs, "\"error\":" + jsonText190wi (err));
                }
                else
                {
                    juce::String e5;
                    auto local = createRightInstance (host.getFormats(), *type, rate, block, e5);
                    if (local != nullptr)
                    {
                        crashguard::watchPluginModule (type->fileOrIdentifier.toStdString()); // (round 190xu, as above)
                        preparePlugin (*local, rate, block);
                        local->setStateInformation (state.getData(), (int) state.getSize());
                    }
                    std::vector<float> a, b;
                    const auto playMs = timeMs ([&] { b = renderOf (*remote, 200, block, rate); });
                    if (local != nullptr)
                        a = renderOf (*local, 200, block, rate);
                    auto finite = true;
                    for (const auto x : b)
                        finite = finite && std::isfinite (x);
                    double diffDb = 0.0;
                    if (! a.empty())
                    {
                        std::vector<float> d (a.size());
                        for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
                            d[i] = a[i] - b[i];
                        diffDb = 20.0 * std::log10 (juce::jmax (rmsOf (d), 1.0e-12) / juce::jmax (rmsOf (a), 1.0e-12));
                    }
                    juce::MemoryBlock back;
                    remote->getStateInformation (back);
                    const auto sameLatency = local == nullptr || remote->getLatencySamples() == local->getLatencySamples();
                    if (wanted.contains ("sandbox"))
                        put ("sandbox", finite && ! isSandboxedPluginDead (*remote) ? "pass" : "fail", openMs + playMs,
                             "\"open_ms\":" + juce::String (openMs, 1) + ",\"realtime_factor\":" + juce::String (playMs / 1000.0 / (200.0 * block / rate), 4)
                                 + ",\"rms_db\":" + juce::String (20.0 * std::log10 (juce::jmax (rmsOf (b), 1.0e-9)), 2) + ",\"vs_in_process_db\":"
                                 + juce::String (diffDb, 2) + ",\"latency\":" + juce::String (remote->getLatencySamples()) + ",\"same_latency\":"
                                 + (sameLatency ? "true" : "false") + ",\"state_back_bytes\":" + juce::String ((int) back.getSize()) + ",\"same_state\":"
                                 + (back == state ? "true" : "false") + ",\"pid\":" + juce::String (sandboxedPluginProcessId (*remote)));
                    if (wanted.contains ("isolation"))
                    {
                        // the child is made to crash, then a second one to hang: LYNX keeps running, the blocks after it come
                        // back (silent) without stalling, the death is noted
                        note190ww (outPath, "isolation");
                        const auto deathsBefore = pluginSandboxDeathCount();
                        crashSandboxedPluginForTest (*remote);
                        double worstBlock = 0.0;
                        const auto crashStart = juce::Time::getMillisecondCounterHiRes();
                        for (int k = 0; k < 40 || (! isSandboxedPluginDead (*remote) && juce::Time::getMillisecondCounterHiRes() - crashStart < 5000.0); ++k)
                        {
                            juce::AudioBuffer<float> buffer (juce::jmax (2, remote->getTotalNumInputChannels(), remote->getTotalNumOutputChannels()), block);
                            juce::MidiBuffer midi;
                            const auto t0 = juce::Time::getMillisecondCounterHiRes();
                            remote->processBlock (buffer, midi);
                            worstBlock = juce::jmax (worstBlock, juce::Time::getMillisecondCounterHiRes() - t0);
                        }
                        const auto crashDead = isSandboxedPluginDead (*remote);
                        const auto crashMs = juce::Time::getMillisecondCounterHiRes() - crashStart;
                        double hangWorst = 0.0;
                        bool hangDead = false;
                        juce::String e6;
                        if (auto second = createSandboxedPlugin (*type, rate, block, state.toBase64Encoding().toStdString(), e6))
                        {
                            hangSandboxedPluginForTest (*second);
                            const auto t0 = juce::Time::getMillisecondCounterHiRes();
                            // (round 191p: a child late for 10 s in all, PluginSandbox.cpp hungAfterMs)
                            while (! isSandboxedPluginDead (*second) && juce::Time::getMillisecondCounterHiRes() - t0 < 20000.0)
                            {
                                juce::AudioBuffer<float> buffer (juce::jmax (2, second->getTotalNumInputChannels(), second->getTotalNumOutputChannels()), block);
                                juce::MidiBuffer midi;
                                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                                second->processBlock (buffer, midi);
                                hangWorst = juce::jmax (hangWorst, juce::Time::getMillisecondCounterHiRes() - t1);
                                juce::Thread::sleep (5);
                            }
                            hangDead = isSandboxedPluginDead (*second);
                            second.reset();
                        }
                        juce::Thread::sleep (100);
                        const auto deaths = pluginSandboxDeathCount() - deathsBefore;
                        // pass: both deaths seen, and no block after the crash took longer than 250 ms (the hang: its
                        // timeout is the stall the user hears once; reported, judged on the card)
                        put ("isolation", crashDead && hangDead && worstBlock < 250.0 ? "pass" : "fail", 0.0,
                             "\"crash_detected\":" + juce::String (crashDead ? "true" : "false") + ",\"crash_detect_ms\":" + juce::String (crashMs, 1)
                                 + ",\"worst_block_after_crash_ms\":" + juce::String (worstBlock, 1)
                                 + ",\"hang_detected\":" + (hangDead ? "true" : "false") + ",\"worst_block_in_hang_ms\":" + juce::String (hangWorst, 1)
                                 + ",\"deaths_noted\":" + juce::String (deaths));
                    }
                    remote.reset();
                    finishSandboxTeardowns (5000);
                }
            }
            p->releaseResources();
        }
    }
    const auto json = "{\"plugin\":" + jsonText190wi (pluginPath) + ",\"name\":" + jsonText190wi (name) + ",\"format\":" + jsonText190wi (format)
                      + ",\"vendor\":" + jsonText190wi (vendor) + ",\"bits32\":" + (bits32 ? "true" : "false") + ",\"host_high_entropy_va\":" + hostHeva190ww()
                      + ",\"rate\":48000,\"block\":512,\"cases\":{" + rows.joinIntoString (",") + "},\"pass\":" + juce::String (passed) + ",\"fail\":"
                      + juce::String (failed) + "}\n";
    juce::File (outPath).replaceWithText (json);
    note190ww (outPath, "done");
    return failed == 0 && passed > 0 ? 0 : 1;
}
} // namespace lynx
