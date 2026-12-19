// renderwav: imports an .flp and renders a pattern with the built-in instruments.
// Usage: renderwav project.flp output.wav [pattern-index] [loops]
// Without an index, picks the pattern with the most notes.
//
// Real-time diagnostics (REA round 87), environment variables:
//   LYNX_BLOCK=n      block size (default 256)
//   LYNX_THREADS=n    n worker threads, as the app's audio engine uses
//   LYNX_REALTIME=1   paces the blocks at real time (the workers sleep between blocks, as with a sound card)
//   LYNX_WARMUP=n     n samples of stopped-transport silence before the song, like FL's render warm-up (1536–2304
//                     samples, REA round 154): the effects' parameter glides settle as in a running app (round 170i)
//   LYNX_SONGEND=stop the transport stops at the song's end (before round 190xx; voices of engines whose stop kills
//                     them, as Ogun / Drumpad / Sakura / BooBass, were cut there). Default: "song" renders play through
//                     their empty tail as the app's export does, so the voices ring out (FL's render)
//   LYNX_TRIM_PDC=0   keep the delay compensation's silence at the start (before round 190xx). Default: dropped, as the
//                     app's export does (Export window "Trim PDC", on by default) and FL's render
//   LYNX_STRETCH=0    keep-pitch samples unstretched (default since rollup 0.1.31 step 8: stretched to the tempo, as the app)
//   LYNX_PROFILE=1    per-channel / per-insert-effect CPU time, heaviest first
//   LYNX_ALLOCS=1     counts the heap allocations made while a block is processed (the audio thread and the
//                     workers; round 167e) and prints where the first distinct ones came from (Linux: addresses for
//                     addr2line -e renderwav)
//   LYNX_EFFECT_REV=n / LYNX_CHANNEL_REV=n  every insert slot / channel at most at engine revision n (attribution)
//   LYNX_EFFECT_REV_SET=n / LYNX_CHANNEL_REV_SET=n  exactly at revision n (round 190zf: a lab binary renders a new revision)
//   LYNX_PDC_TRIM=0   keep the reported plug-in delay at the start (default since round 190wp: trimmed, as the app's export)
//   LYNX_STOP_AT_END=1 "song": stop the transport at the music's end (default since round 190wp: it plays through the
//                     1 s tail, as the app's export and FL's render)
// The block timing report (budget = block duration) is always printed.

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include <algorithm>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <chrono>
#include <thread>
#include <time.h>
#include <atomic>
#include <new>
#if defined(__linux__)
 #include <execinfo.h>
#endif
#if defined(_WIN32)
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <mmsystem.h>
#endif

#if defined(__linux__)
 #include <linux/perf_event.h>
 #include <sys/ioctl.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif
#include "WavReader.h"
#include "core/FlpImport.h"
#include "core/PluginSubstitutes.h"
#include "core/RackRenderer.h"
#include "core/WorkerPool.h"
#include "core/TimeStretch.h"
#include "core/TempoMap.h"
#include "core/ExportOptions.h"

// LYNX_ALLOCS: every operator new while `counting` is set (inside RackRenderer::process) is counted
namespace allocs
{
std::atomic<bool> counting { false };
std::atomic<long> count { 0 };
constexpr int maxSites = 96, depth = 12;
struct Site
{
    void* frames[depth] {};
    int n = 0;
    long hits = 0;
};
Site sites[maxSites];
std::atomic<int> siteCount { 0 };
std::atomic_flag recording = ATOMIC_FLAG_INIT;

void note() noexcept
{
    count.fetch_add (1, std::memory_order_relaxed);
#if defined(__linux__)
    if (recording.test_and_set()) // (one at a time; backtrace() itself may allocate once: not counted, flag held)
        return;
    counting.store (false);
    void* f[depth + 2];
    const auto n = backtrace (f, depth + 2);
    const auto used = std::max (0, n - 2);
    bool found = false;
    for (int i = 0; i < siteCount.load() && ! found; ++i)
        if (sites[i].n == used && std::equal (f + 2, f + 2 + used, sites[i].frames))
            found = ++sites[i].hits > 0;
    if (! found && siteCount.load() < maxSites)
    {
        auto& s = sites[siteCount.load()];
        s.n = used;
        std::copy (f + 2, f + 2 + used, s.frames);
        s.hits = 1;
        siteCount.fetch_add (1);
    }
    counting.store (true);
    recording.clear();
#endif
}
} // namespace allocs

void* operator new (std::size_t n)
{
    if (allocs::counting.load (std::memory_order_relaxed))
        allocs::note();
    if (auto* p = std::malloc (n > 0 ? n : 1))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    if (allocs::counting.load (std::memory_order_relaxed))
        allocs::note();
    return std::malloc (n > 0 ? n : 1);
}
void* operator new[] (std::size_t n, const std::nothrow_t& t) noexcept { return operator new (n, t); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
// like the app's audio threads: MMCSS "Pro Audio" on Windows (with a 1 ms timer for the real-time pacing)
void realtimePriority()
{
#if defined(_WIN32)
    using AvSet = void* (__stdcall*) (const wchar_t*, unsigned long*);
    static const auto avSet = [] () -> AvSet {
        if (auto* avrt = LoadLibraryW (L"avrt.dll"))
            return reinterpret_cast<AvSet> (reinterpret_cast<void*> (GetProcAddress (avrt, "AvSetMmThreadCharacteristicsW")));
        return nullptr;
    }();
    unsigned long task = 0;
    if (avSet == nullptr || avSet (L"Pro Audio", &task) == nullptr)
        SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
#endif
}

void writeWav (const char* path, const std::vector<float>& left, const std::vector<float>& right, int sampleRate)
{
    std::ofstream out (path, std::ios::binary);
    auto u32 = [&] (std::uint32_t v) { out.write ((const char*) &v, 4); };
    auto u16 = [&] (std::uint16_t v) { out.write ((const char*) &v, 2); };
    const auto frames = (std::uint32_t) left.size();
    const auto dataBytes = frames * 4;

    out.write ("RIFF", 4);
    u32 (36 + dataBytes);
    out.write ("WAVEfmt ", 8);
    u32 (16);
    u16 (1);  // PCM
    u16 (2);  // stereo
    u32 ((std::uint32_t) sampleRate);
    u32 ((std::uint32_t) sampleRate * 4);
    u16 (4);
    u16 (16);
    out.write ("data", 4);
    u32 (dataBytes);

    for (std::uint32_t i = 0; i < frames; ++i)
        for (float s : { left[i], right[i] })
        {
            const auto clipped = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
            u16 ((std::uint16_t) (std::int16_t) (clipped * 32767.0f));
        }
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: renderwav project.flp output.wav [pattern] [loops]\n");
        return 2;
    }

    std::ifstream in (argv[1], std::ios::binary);
    std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());

    lynx::Song song;

    // On Linux/WSL FL lives under /mnt/c; the .flp paths use backslashes.
    const std::string flRoot = std::getenv ("FL_ROOT") ? std::getenv ("FL_ROOT")
#if defined(_WIN32)
                                                       : "C:/Program Files/Image-Line/FL Studio 2026";
#else
                                                       : "/mnt/c/Program Files/Image-Line/FL Studio 2026";
#endif
    auto toLocal = [] (std::string p) {
        std::replace (p.begin(), p.end(), '\\', '/');
        // absolute Windows paths ("C:/...") → the WSL mount ("/mnt/c/...")
#if ! defined(_WIN32) // (the Windows build of this tool reads them as they are)
        if (p.size() > 2 && p[1] == ':' && p[2] == '/' && std::isalpha ((unsigned char) p[0]))
            p = "/mnt/" + std::string (1, (char) std::tolower ((unsigned char) p[0])) + p.substr (2);
#endif
        return p;
    };

    lynx::FlpImportOptions options;
    options.roots = { flRoot, flRoot + "/Data", "" };
    // round 191g-C: LYNX_CHANNEL_REV_SET also reaches the import's own revision-gated choices (FlpImportOptions::channelRev)
    if (const char* e = std::getenv ("LYNX_CHANNEL_REV_SET"); e != nullptr && std::atoi (e) > 0)
        options.channelRev = std::atoi (e);
    options.fileExists = [&] (const std::string& p) { return std::filesystem::exists (toLocal (p)); };
    options.readFile = [&] (const std::string& p) { // (the rack compressors' presets of Harmless/Harmor)
        std::ifstream f (toLocal (p), std::ios::binary);
        return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    };

    // LYNX_REPORT=1: the import report (what is converted, approximated, unsupported, not reproduced, dropped) after the
    // import (round 190pr: the demo song sweep's "what remains")
    lynx::FlpImportReport report;
    const bool printReport = std::getenv ("LYNX_REPORT") != nullptr;
    if (printReport)
        options.report = &report;

    const auto importStart = std::chrono::steady_clock::now();
    try
    {
        const auto parsed = flp::parseProject (bytes);
        song = lynx::importFlp (parsed, options);
        if (printReport)
        {
            // the automation targets: clips (0xE3), song-start values (0xD8), pattern events (0xDF: per target, value range)
            const auto who = [&] (flp::ControlId id) {
                std::string s;
                if (id.isChannel())
                {
                    for (const auto& c : parsed.channels)
                        if (c.index == id.channel())
                            s = "ch " + std::to_string (c.index) + " " + c.name + " [" + c.pluginName + "]";
                }
                else if (id.isMixer())
                {
                    s = "insert " + std::to_string (id.track()) + " slot " + std::to_string (id.slot());
                    for (const auto& ins : parsed.mixer)
                        if (ins.index == id.track())
                            for (const auto& sl : ins.slots)
                                if (sl.index == id.slot())
                                    s += " [" + sl.plugin + "]";
                }
                char b[64];
                std::snprintf (b, sizeof b, " param 0x%04x (%d)", id.param(), id.param() >= 0x8000 ? id.param() - 0x8000 : -1);
                return s + b;
            };
            for (const auto& l : parsed.automationLinks)
                std::printf ("auto clip ch %d -> %s\n", l.channel, who (l.target).c_str());
            for (const auto& c : parsed.initControls)
                std::printf ("init value %s = %d\n", who (c.id).c_str(), c.value);
            std::map<std::uint32_t, std::pair<std::int32_t, std::int32_t>> ranges;
            std::map<std::uint32_t, int> counts;
            for (const auto& p : parsed.patterns)
                for (const auto& e : p.controlEvents)
                {
                    auto [it, fresh] = ranges.try_emplace (e.id.raw, e.value, e.value);
                    it->second.first = std::min (it->second.first, e.value);
                    it->second.second = std::max (it->second.second, e.value);
                    ++counts[e.id.raw];
                }
            for (const auto& [id, r] : ranges)
                std::printf ("pattern events %s: %d events, %d..%d\n", who (flp::ControlId { id }).c_str(), counts[id], r.first, r.second);
            const auto list = [] (const char* what, const std::map<std::string, int>& m) {
                for (const auto& [k, n] : m)
                    std::printf ("report %s: %s x%d\n", what, k.c_str(), n);
            };
            list ("converted", report.converted);
            list ("approximated", report.approximated);
            list ("unsupported", report.unsupported);
            list ("not reproduced", report.notReproduced);
            list ("dropped effect", report.droppedEffects);
            list ("partial effect", report.partialEffects);
            if (report.missingSamples > 0)
                std::printf ("report missing samples: %d\n", report.missingSamples);
            // the tempo map: the song's tempo every 4 bars and its playing time there
            {
                double seconds = 0.0;
                const auto bar = (double) song.barTicks();
                std::int64_t end = 0;
                for (const auto& c : song.playlist)
                    end = std::max (end, c.end());
                for (double t = 0.0; t < (double) end; t += 1.0)
                {
                    const auto bpm = song.tempoAt (t);
                    if (std::fmod (t, 4.0 * bar) == 0.0)
                        std::printf ("tempo at bar %d: %.3f BPM, %.3f s\n", (int) (t / bar) + 1, bpm, seconds);
                    seconds += 60.0 / (bpm * (double) lynx::ppq);
                }
                std::printf ("tempo map end %.3f s\n", seconds);
            }
        }
        std::printf ("import: %.0f ms\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - importStart).count());
        std::size_t held = 0; // FL's held step notes (round 190oz)
        for (const auto& pat : song.patterns)
            for (const auto& n : pat.notes)
                held += n.heldStep() ? 1 : 0;
        if (held > 0)
            std::printf ("held step notes: %zu\n", held);
    }
    catch (const flp::Error& e)
    {
        std::fprintf (stderr, "error: %s\n", e.what());
        return 1;
    }

    // LYNX_SOLO="i j …": only those LYNX channels play (every other channel muted), e.g. one channel's silence check
    if (const char* e = std::getenv ("LYNX_SOLO"))
    {
        std::vector<bool> keep (song.channels.size(), false);
        std::istringstream list (e);
        for (int i = 0; list >> i;)
            if (i >= 0 && i < (int) keep.size())
                keep[(std::size_t) i] = true;
        for (std::size_t i = 0; i < song.channels.size(); ++i)
            if (! keep[i])
                song.channels[i].muted = true;
    }

    // LYNX_EFFECT_REV=n / LYNX_CHANNEL_REV=n: every insert slot / channel at most at that engine revision (round 190wp: which
    // revision-gated engine change moved a render, e.g. a gold song's hash). LYNX_EFFECT_REV_SET=n / LYNX_CHANNEL_REV_SET=n
    // (round 190zf): exactly n, also upwards (a lab binary whose core was built with the older defaults renders a new
    // revision's law as a new import would get it)
    const bool setRev = std::getenv ("LYNX_EFFECT_REV_SET") != nullptr || std::getenv ("LYNX_CHANNEL_REV_SET") != nullptr;
    if (setRev)
    {
        // (round 190zq: _putenv_s on Windows: the cross-OS CI job builds renderwav with MinGW, which has no setenv)
        const auto put = [] (const char* name, const char* value) {
#if defined(_WIN32)
            _putenv_s (name, value);
#else
            setenv (name, value, 1);
#endif
        };
        if (const char* e = std::getenv ("LYNX_EFFECT_REV_SET"); e != nullptr)
            put ("LYNX_EFFECT_REV", e);
        if (const char* e = std::getenv ("LYNX_CHANNEL_REV_SET"); e != nullptr)
            put ("LYNX_CHANNEL_REV", e);
    }
    if (std::getenv ("LYNX_EFFECT_REV") != nullptr || std::getenv ("LYNX_CHANNEL_REV") != nullptr)
    {
        // (round 190yu: the slots inside a container too, e.g. an FL Studio Mobile Rack FX's modules, and a Patcher's
        // nodes: its effects, their split-band heads and its generators, in mixer slots and in Patcher channels)
        const int fxCap = std::getenv ("LYNX_EFFECT_REV") != nullptr ? std::atoi (std::getenv ("LYNX_EFFECT_REV")) : 1 << 30;
        const int chCap = std::getenv ("LYNX_CHANNEL_REV") != nullptr ? std::atoi (std::getenv ("LYNX_CHANNEL_REV")) : 1 << 30;
        struct Cap
        {
            int fx, ch;
            bool exact;
            void patch (lynx::PatcherDoc& doc) const
            {
                for (auto& node : doc.nodes)
                {
                    slot (node.effect);
                    channel (node.channel);
                    for (auto& b : node.busHeads)
                        if (b.head.has_value())
                            slot (*b.head);
                }
            }
            void slot (lynx::EffectSlot& s) const
            {
                s.engineRev = exact && fx != (1 << 30) ? fx : std::min (s.engineRev, fx);
                for (auto& b : s.branches)
                    for (auto& child : b.chain)
                        slot (child);
                patch (s.patcher);
            }
            void channel (lynx::ChannelDef& c) const
            {
                c.engineRev = exact && ch != (1 << 30) ? ch : std::min (c.engineRev, ch);
                patch (c.patcher);
            }
        } const cap { fxCap, chCap, setRev };
        for (auto& track : song.mixer)
            for (auto& fx : track.effects)
                cap.slot (fx);
        for (auto& c : song.channels)
            cap.channel (c);
    }

    // LYNX_SUBSTITUTES=1: third-party effects become their LYNX substitutes, as in the app when none is installed
    // (otherwise they stay unresolved, i.e. silent pass-through); LYNX_DISABLE="t.k t.k": those insert slots off
    if (const char* e = std::getenv ("LYNX_SUBSTITUTES"); e != nullptr && std::atoi (e) != 0)
    {
        const auto context = lynx::substituteContextOf (song);
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (std::size_t k = 0; k < song.mixer[t].effects.size(); ++k)
                if (auto& fx = song.mixer[t].effects[k]; fx.kind == lynx::EffectKind::plugin && fx.plugin.foreign.format != lynx::ForeignPlugin::Format::none
                    && lynx::substituteEffectSlot (fx, lynx::pluginIdentity (fx.plugin.foreign), context))
                    std::printf ("insert %d: %s -> %s (slot %d.%d)\n", (int) t, lynx::substituteOriginalName (fx).c_str(), lynx::effectInfo (fx.kind).name, (int) t, (int) k);
    }
    // LYNX_SUBSTITUTES_BYPASS=1: the project's "substitutes bypassed" switch on (A/B)
    if (const char* e = std::getenv ("LYNX_SUBSTITUTES_BYPASS"); e != nullptr && std::atoi (e) != 0)
        song.substitutesBypassed = true;
    // LYNX_PARAM="t.k.p=v …": insert t, slot k, parameter p set to the normalised value v (experiments)
    if (const char* e = std::getenv ("LYNX_PARAM"))
    {
        std::istringstream list (e);
        std::string item;
        while (list >> item)
        {
            int t = -1, k = -1, prm = -1;
            float v = 0.0f;
            if (std::sscanf (item.c_str(), "%d.%d.%d=%f", &t, &k, &prm, &v) == 4 && t >= 0 && t < (int) song.mixer.size() && k >= 0
                && k < (int) song.mixer[(std::size_t) t].effects.size() && prm >= 0 && prm < lynx::maxEffectParams)
                song.mixer[(std::size_t) t].effects[(std::size_t) k].params[(std::size_t) prm] = v;
        }
    }
    // LYNX_MUTE="name|name…": channels with these names muted (round 190ov: what one channel adds to a render)
    if (const char* e = std::getenv ("LYNX_MUTE"))
    {
        std::string list = std::string ("|") + e + "|";
        for (auto& c : song.channels)
            if (list.find ("|" + c.name + "|") != std::string::npos)
                c.muted = true;
    }
    if (const char* e = std::getenv ("LYNX_DISABLE"))
    {
        std::istringstream list (e);
        std::string item;
        while (list >> item)
            if (const auto dot = item.find ('.'); dot != std::string::npos)
            {
                const auto t = (std::size_t) std::atoi (item.substr (0, dot).c_str()), k = (std::size_t) std::atoi (item.substr (dot + 1).c_str());
                if (t < song.mixer.size() && k < song.mixer[t].effects.size())
                    song.mixer[t].effects[k].enabled = false;
            }
    }

    // "song" instead of the index: the whole song (playlist), like the app's export
    const bool wholeSong = argc > 3 && std::string (argv[3]) == "song";
    std::int64_t songTicks = 0, playedTail = 0;

    if (wholeSong) // with the app's empty tail (1 s), so the song does not wrap to its start inside the rendered tail
    {
        const auto tail = (std::int64_t) std::ceil (lynx::ticksPerSample (song.bpm, 44100) * 44100.0);
        // round 190wp: the transport keeps playing through the tail, as in the app's export (the tail is an empty
        // pattern of the export song) and FL's render; before, it stopped at the music's end and cut releases (Sytrus'
        // Cicada fell to zero at 2 s where FL rings to 4.6 s). LYNX_STOP_AT_END=1: the old behaviour
        if (! std::getenv ("LYNX_STOP_AT_END"))
            playedTail = tail;
        // round 190pr: following the Start / skip / pause markers, as the app's export (and FL's) when Song::exportMarkers is on
        if (const auto spans = lynx::exportopts::exportSpans (song); spans.size() > 1 || (spans.size() == 1 && spans.front().first > 0))
        {
            lynx::exportopts::Options o;
            o.range = lynx::exportopts::Range::song;
            o.disableMaxPolyphony = false; // (as this tool renders every other song)
            std::int64_t loopTicks = 0;
            song = lynx::exportopts::makeRenderSong (song, o, tail, songTicks, loopTicks);
            std::printf ("export follows the markers: %zu span(s), from tick %lld\n", spans.size(), (long long) spans.front().first);
        }
        else
            song = lynx::makeExportSong (song, true, tail, songTicks);
    }

    int chosen = argc > 3 && ! wholeSong ? std::atoi (argv[3]) : -1;

    if (chosen < 0 || chosen >= (int) song.patterns.size())
    {
        chosen = 0;
        for (int i = 0; i < (int) song.patterns.size(); ++i)
            if (song.patterns[(std::size_t) i].notes.size() > song.patterns[(std::size_t) chosen].notes.size())
                chosen = i;
    }

    song.currentPattern = chosen;
    const int loops = argc > 4 ? std::max (1, std::atoi (argv[4])) : 2;
    const auto& pattern = song.patterns[(std::size_t) chosen];
    const auto lengthTicks = wholeSong ? songTicks : pattern.effectiveLength (song.meter()) * loops;

    constexpr int sampleRate = 44100;
    const int blockSize = std::getenv ("LYNX_BLOCK") ? std::clamp (std::atoi (std::getenv ("LYNX_BLOCK")), 16, 8192) : 256;
    const auto tps = lynx::ticksPerSample (song.bpm, sampleRate);
    // round 190pr: with tempo automation / tempo events the transport moves at the block's tempo, as the app's does
    // (RackRenderer::currentBpm; before, this tool played every song at its start tempo: Secret Agent Rendezvous' first
    // 24 bars at 110 instead of FL's 120 BPM); LYNX_FIXEDTEMPO=1: the old clock
    const bool followTempo = lynx::tempomap::active (song) && std::getenv ("LYNX_FIXEDTEMPO") == nullptr;
    auto totalSamples = followTempo ? (std::size_t) std::ceil (song.secondsForTicks (lengthTicks) * sampleRate) + sampleRate
                                    : (std::size_t) (lengthTicks / tps) + sampleRate; // +1 s of tail
    if (const char* s = std::getenv ("LYNX_SECONDS"); s != nullptr && std::atof (s) > 0) // benchmark: render only the start
        totalSamples = std::min (totalSamples, (std::size_t) (std::atof (s) * sampleRate));

    std::printf ("%.1f BPM, %zu channels, pattern \"%s\" (%zu notes), %d loops, %.1f s\n", song.bpm,
                 song.channels.size(), pattern.name.c_str(), pattern.notes.size(), loops,
                 (double) totalSamples / sampleRate);

    for (std::size_t i = 0; i < song.channels.size(); ++i)
    {
        static const char* kinds[] = { "kick", "snare", "hat", "clap", "synth", "sampler", "audio clip", "plugin", "controller", "sakura", "drumpad", "boobass", "drumsynth", "harmless", "sytrus", "harmor", "gms", "morphine", "ogun", "minisynth", "dx10", "kepler", "poizone", "fruit kick", "bassdrum", "toxic", "threeosc", "autogun", "transistor bass", "simsynth", "wasp", "plucked", "beepmap", "sawer", "flkeys", "granulizer", "drumaxx", "slayer", "fruity dance", "directwave", "midi out", "patcher", "soundfont", "layer", "dashboard", "voltage", "vfx", "video player", "kepler exo", "wavetraveller", "fruity slicer", "slicex" };
        const auto k = (std::size_t) song.channels[i].instrument;
        std::printf ("  %2zu %-28s -> %s\n", i, song.channels[i].name.c_str(), k < std::size (kinds) ? kinds[k] : "?");
    }

    // like the app's export: instruments with FL render-quality settings use them (LYNX_LIVE=1: the live ones)
    lynx::setOfflineRendering (std::getenv ("LYNX_LIVE") == nullptr);
    lynx::setRenderInProgress (true); // (an export, whatever its quality: FL's generator calls as FL's /R, core/FlCalls.h)
    std::map<std::string, std::shared_ptr<const lynx::SampleData>> cache;
    const auto buildStart = std::chrono::steady_clock::now();
    lynx::RackState::Factories factories;
    factories.samples = [&] (const std::string& p) {
        auto& entry = cache[p];
        if (entry == nullptr)
            entry = lynx::tools::readWav (toLocal (p));
        if (entry == nullptr)
            std::printf ("  (could not read %s)\n", p.c_str());
        return entry;
    };
    // Keep-pitch samples are time-stretched to the tempo as in the app (its sample library does the same stretch, cached;
    // round 190gn's LYNX_STRETCH=1, the default since rollup 0.1.31 step 8 so measurements match the app: round 190pt found
    // the Vocodex demo's "silence" was renderwav's unstretched clips). LYNX_STRETCH=0 plays them unstretched (the old default).
    std::size_t stretchedCount = 0;
    if (const char* e = std::getenv ("LYNX_STRETCH"); e == nullptr || e[0] != '0')
        factories.stretchedSamples = [&] (const std::string& p, double ratio, lynx::StretchMethod method, double semitones,
                                          const lynx::StretchMap& map, const lynx::StretchOptions& options) -> std::shared_ptr<const lynx::SampleData> {
            const auto original = factories.samples (p);
            if (original == nullptr)
                return nullptr;
            ++stretchedCount;
            return map.empty() ? lynx::timeStretch (*original, ratio, method, semitones, options)
                               : lynx::timeStretchMapped (*original, map, method, semitones, options);
        };
    auto state = lynx::RackState::build (song, nullptr, sampleRate, factories);
    if (factories.stretchedSamples)
        std::printf ("keep-pitch samples stretched to the tempo: %zu (LYNX_STRETCH=0: unstretched)\n", stretchedCount);
    else
        std::printf ("keep-pitch samples NOT stretched (LYNX_STRETCH=0)\n");
    std::printf ("rack build: %.0f ms\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - buildStart).count());
    {
        std::size_t edges = 0, delayed = 0, tracksWithFx = 0;
        for (const auto& ins : state->mixerInputs)
            for (const auto& in : ins)
            {
                ++edges;
                const auto& d = state->sendDelays[(std::size_t) in.source];
                delayed += (std::size_t) in.delay < d.size() && d[(std::size_t) in.delay] != nullptr;
            }
        for (const auto& t : song.mixer)
            tracksWithFx += ! t.effects.empty();
        std::printf ("mixer: %zu edges (%zu with PDC delay), %zu tracks with effects\n", edges, delayed, tracksWithFx);
    }
    // LYNX_LISTFX=1: every mixer track with effects or sends: fader, effects (kind, on, mix, unresolved plugins), sends
    // (round 190pr: where a demo song's level goes)
    if (std::getenv ("LYNX_LISTFX") != nullptr)
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
        {
            const auto& tr = song.mixer[t];
            if (tr.effects.empty() && tr.sends.empty() && t != 0)
                continue;
            std::printf ("track %3zu %-24s vol %.3f pan %+.2f%s%s:", t, tr.name.c_str(), tr.volume, tr.pan, tr.muted ? " MUTED" : "",
                         tr.toMaster ? "" : " (not to master)");
            for (const auto& fx : tr.effects)
                std::printf (" [@%d %s%s%s mix %.2f]", fx.row, lynx::effectInfo (fx.kind).name, fx.enabled ? "" : " off",
                             fx.kind == lynx::EffectKind::plugin ? (" " + fx.plugin.name + (fx.plugin.foreign.format != lynx::ForeignPlugin::Format::none ? " UNRESOLVED" : "")).c_str() : "",
                             fx.mix);
            for (const auto& s : tr.sends)
                std::printf (" ->%d(%.2f)", s.target, s.level);
            std::printf ("\n");
        }
    lynx::RackRenderer renderer;
    // LYNX_THREADS=n: n worker threads for the channels and mixer layers, as the app's audio engine uses
    std::unique_ptr<lynx::WorkerPool> pool;
    if (const char* t = std::getenv ("LYNX_THREADS"); t != nullptr && std::atoi (t) > 0)
    {
        pool = std::make_unique<lynx::WorkerPool> (std::atoi (t), [] { realtimePriority(); });
        renderer.setWorkerPool (pool.get());
    }
    renderer.prepare (sampleRate, std::max (2048, blockSize));
    const bool profile = std::getenv ("LYNX_PROFILE") != nullptr;
    const bool countAllocs = std::getenv ("LYNX_ALLOCS") != nullptr;
    long blocksWithAllocs = 0;
    const bool realtime = std::getenv ("LYNX_REALTIME") != nullptr;
#if defined(_WIN32)
    timeBeginPeriod (1);
    realtimePriority();
#endif
    renderer.setProfiling (profile);

    // round 190wp: like the app's export (ExportOptions::trimPdc, on by default) and FL's render, the latency the Master
    // output carries (the effects' look-ahead: Fruity Limiter 2 ms, Maximus's LMH delay) is cut from the start, so the
    // file lines up with the project's timeline; the render runs that much longer so the length stays the same.
    // LYNX_PDC_TRIM=0: the old file (the reported latency left in it: W1's 88 / 153-sample "lags" against FL)
    // (round 190xx built the same trim as LYNX_TRIM_PDC: either variable at 0 keeps the latency; rollup 190yj)
    const bool pdcTrimOn = (std::getenv ("LYNX_PDC_TRIM") == nullptr || std::getenv ("LYNX_PDC_TRIM")[0] != '0')
                           && (std::getenv ("LYNX_TRIM_PDC") == nullptr || std::getenv ("LYNX_TRIM_PDC")[0] != '0');
    const auto pdcTrim = pdcTrimOn ? (std::size_t) std::max (0, state->pdc.total) : 0;
    const auto keptSamples = totalSamples;
    totalSamples += pdcTrim;
    if (pdcTrim > 0)
        std::printf ("PDC trim: %zu samples (the Master's reported latency; LYNX_PDC_TRIM=0 keeps it)\n", pdcTrim);

    // round 190xx: a "song" render plays on through its empty tail, as the app's export (the render song's tail clip keeps
    // the transport running); stopping at the music's end called every instrument's transportStopped(), which ends the
    // voices of Ogun, Drumpad, Sakura and BooBass at once where FL (and the app) let them ring out
    const bool playThroughTail = wholeSong && (std::getenv ("LYNX_SONGEND") == nullptr || std::string (std::getenv ("LYNX_SONGEND")) != "stop");
    std::vector<float> left (totalSamples), right (totalSamples);
    // the units whose latency is only known after their first block (the app then re-plans PDC once)
    const auto latenciesBefore = state->currentLatencies();
    const auto started = std::chrono::steady_clock::now();
    double tick = 0.0;
    const double budgetMs = 1000.0 * blockSize / sampleRate;
    std::vector<double> wallMs, cpuMs;
    auto threadCpuMs = [] {
#if defined(_WIN32)
        FILETIME created, exited, kernel, user;
        GetThreadTimes (GetCurrentThread(), &created, &exited, &kernel, &user);
        return (((std::uint64_t) user.dwHighDateTime << 32 | user.dwLowDateTime) + ((std::uint64_t) kernel.dwHighDateTime << 32 | kernel.dwLowDateTime)) * 1e-4;
#else
        timespec ts {};
        clock_gettime (CLOCK_THREAD_CPUTIME_ID, &ts);
        return ts.tv_sec * 1000.0 + ts.tv_nsec * 1e-6;
#endif
    };

    if (const char* w = std::getenv ("LYNX_WARMUP"); w != nullptr && std::atoi (w) > 0)
    {
        std::vector<float> wl ((std::size_t) blockSize), wr ((std::size_t) blockSize);
        for (int done = 0, total = std::atoi (w); done < total; done += blockSize)
        {
            const int n = std::min (blockSize, total - done);
            std::fill (wl.begin(), wl.end(), 0.0f);
            std::fill (wr.begin(), wr.end(), 0.0f);
            renderer.process (state.get(), false, 0.0, n, wl.data(), wr.data());
        }
    }

    // round 191g-B: LYNX_BLOCKINSTR=1 counts the user-space instructions of every block (Linux perf counter) and prints
    // the median / p99 / worst block and where the worst ones are (exact numbers for the spikes of a preset's note-ons)
    std::vector<long long> blockInstr;
#if defined(__linux__)
    int instrFd = -1;
    if (std::getenv ("LYNX_BLOCKINSTR") != nullptr)
    {
        perf_event_attr a {};
        a.type = PERF_TYPE_HARDWARE;
        a.size = sizeof (a);
        a.config = PERF_COUNT_HW_INSTRUCTIONS;
        a.disabled = 1;
        a.exclude_kernel = 1;
        a.exclude_hv = 1;
        instrFd = (int) syscall (SYS_perf_event_open, &a, 0, -1, -1, 0);
        if (instrFd < 0)
            std::printf ("LYNX_BLOCKINSTR: no instruction counter here\n");
    }
#endif
    for (std::size_t pos = 0; pos < totalSamples; pos += blockSize)
    {
        const auto n = (int) std::min<std::size_t> (blockSize, totalSamples - pos);
        const bool playing = playThroughTail || tick < (double) (lengthTicks + playedTail);
        const auto t0 = std::chrono::steady_clock::now();
        const auto c0 = threadCpuMs();
        const auto allocsBefore = allocs::count.load();
        allocs::counting.store (countAllocs);
#if defined(__linux__)
        if (instrFd >= 0)
            ioctl (instrFd, PERF_EVENT_IOC_RESET, 0), ioctl (instrFd, PERF_EVENT_IOC_ENABLE, 0);
#endif
        renderer.process (state.get(), playing, tick, n, left.data() + pos, right.data() + pos);
#if defined(__linux__)
        if (instrFd >= 0)
        {
            ioctl (instrFd, PERF_EVENT_IOC_DISABLE, 0);
            long long v = -1;
            if (::read (instrFd, &v, sizeof (v)) == (ssize_t) sizeof (v))
                blockInstr.push_back (v);
        }
#endif
        allocs::counting.store (false);
        blocksWithAllocs += allocs::count.load() != allocsBefore;
        wallMs.push_back (std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
        cpuMs.push_back (threadCpuMs() - c0);
        tick += n * (followTempo ? lynx::ticksPerSample (renderer.currentBpm(), sampleRate) : tps);

        if (realtime) // the next block starts one block later, like a sound card's callback
            std::this_thread::sleep_until (started + std::chrono::microseconds ((long long) ((pos + (std::size_t) n) * 1.0e6 / sampleRate)));
    }

    {
        const auto after = state->currentLatencies();
        std::size_t index = song.channels.size();
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (std::size_t k = 0; k < state->effects[t].size(); ++k, ++index)
                if (index < after.size() && after[index] != latenciesBefore[index])
                    std::printf ("latency changed after the first block: insert %zu slot %zu %s: %d -> %d\n", t, k + 1,
                                 lynx::effectInfo (song.mixer[t].effects[k].kind).name, latenciesBefore[index], after[index]);
    }
    std::printf ("render: %.0f ms\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - started).count());
    if (! blockInstr.empty())
    {
        auto v = blockInstr;
        std::sort (v.begin(), v.end());
        const auto med = (double) std::max (1LL, v[v.size() / 2]);
        const auto p99 = (double) v[std::min (v.size() - 1, (std::size_t) (0.99 * (double) v.size()))];
        long long sum = 0;
        for (auto x : blockInstr)
            sum += x;
        std::printf ("block instructions: %zu blocks, per sample %.1f, median %.0f, p99 %.0f, worst %lld; p99 / median %.3f, worst / median %.3f\n",
                     v.size(), (double) sum / (double) totalSamples, med, p99, v.back(), p99 / med, (double) v.back() / med);
        std::vector<std::size_t> order (blockInstr.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort (order.begin(), order.end(), [&] (std::size_t a, std::size_t b) { return blockInstr[a] > blockInstr[b]; });
        std::printf ("worst blocks:");
        for (std::size_t i = 0; i < order.size() && i < 8; ++i)
            std::printf (" %.3fs=%.2fx", (double) (order[i] * (std::size_t) blockSize) / sampleRate, (double) blockInstr[order[i]] / med);
        std::printf ("\n");
    }
    {
        auto report = [&] (const char* what, std::vector<double> v) {
            if (v.empty())
                return;
            double sum = 0.0;
            std::size_t over = 0, nearly = 0;
            for (auto x : v)
                sum += x, over += x >= budgetMs, nearly += x >= 0.8 * budgetMs && x < budgetMs;
            std::sort (v.begin(), v.end());
            auto pct = [&] (double p) { return v[std::min (v.size() - 1, (std::size_t) (p * (double) v.size()))]; };
            std::printf ("blocks %s: %zu x %d samples (budget %.2f ms): mean %.0f%%, p50 %.0f%%, p99 %.0f%%, max %.0f%%; "
                         "over budget %zu (%.2f%%), 80-100%% %zu\n",
                         what, v.size(), blockSize, budgetMs, 100.0 * sum / (double) v.size() / budgetMs, 100.0 * pct (0.5) / budgetMs,
                         100.0 * pct (0.99) / budgetMs, 100.0 * v.back() / budgetMs, over, 100.0 * (double) over / (double) v.size(), nearly);
        };
        report ("wall", wallMs);
        {
            // where the slowest blocks were (seconds into the render)
            std::vector<std::size_t> order (cpuMs.size());
            for (std::size_t i = 0; i < order.size(); ++i)
                order[i] = i;
            const auto& by = pool == nullptr ? cpuMs : wallMs;
            std::sort (order.begin(), order.end(), [&] (std::size_t a, std::size_t b) { return by[a] > by[b]; });
            std::printf ("slowest blocks:");
            for (std::size_t i = 0; i < order.size() && i < 8; ++i)
                std::printf (" %.2fs=%.0f%%", (double) (order[i] * (std::size_t) blockSize) / sampleRate, 100.0 * by[order[i]] / budgetMs);
            std::printf ("\n");
        }
        if (pool == nullptr)
            report ("thread-cpu", cpuMs);
#if ! defined(LYNX_OLDPOOL)
        if (pool != nullptr)
            std::printf ("workers: %d threads ran %llu indices, %llu wake-ups\n", pool->workers(),
                         (unsigned long long) pool->indicesRunByWorkers(), (unsigned long long) pool->wakeUps());
#endif
    }

    if (countAllocs)
    {
        std::printf ("allocations while processing: %ld in %ld of %zu blocks\n", allocs::count.load(), blocksWithAllocs, wallMs.size());
        for (int i = 0; i < allocs::siteCount.load(); ++i)
        {
            std::printf ("  site %d (%ld):", i, allocs::sites[i].hits);
#if defined(__linux__)
            if (char** names = backtrace_symbols (allocs::sites[i].frames, allocs::sites[i].n))
            {
                for (int k = 0; k < allocs::sites[i].n; ++k)
                    std::printf (" %s", std::strrchr (names[k], '(') != nullptr ? std::strrchr (names[k], '(') : names[k]);
                std::free (names);
            }
#endif
            std::printf ("\n");
        }
    }

    if (profile)
    {
        const auto& u = renderer.unitTimes();
        const auto total = (double) u.processNs.load();
        struct Row
        {
            double ns;
            std::string name;
            double maxNs = 0.0;
        };
        std::vector<Row> rows;
        for (std::size_t c = 0; c < song.channels.size() && c < (std::size_t) lynx::RackRenderer::maxChannels; ++c)
            if (const auto ns = (double) u.channelNs[c].load(); ns > 0.0)
                rows.push_back ({ ns, "channel " + std::to_string (c) + " \"" + song.channels[c].name + "\"", (double) u.channelMaxNs[c].load() });
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (std::size_t k = 0; k < song.mixer[t].effects.size() && k < (std::size_t) lynx::maxEffectSlots; ++k)
                if (const auto ns = (double) u.effectNs[t * lynx::maxEffectSlots + k].load(); ns > 0.0)
                    rows.push_back ({ ns, "insert " + std::to_string (t) + " slot " + std::to_string (k + 1) + " "
                                              + lynx::effectInfo (song.mixer[t].effects[k].kind).name
                                              + (song.mixer[t].effects[k].plugin.name.empty() ? "" : " (" + song.mixer[t].effects[k].plugin.name + ")"),
                                          (double) u.effectMaxNs[t * lynx::maxEffectSlots + k].load() });
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.ns > b.ns; });
        const auto audioMs = 1000.0 * (double) u.processedSamples.load() / sampleRate;
        std::printf ("profile: process %.0f ms for %.0f ms of audio (units below are CPU time, summed over threads)\n", total * 1e-6, audioMs);
        for (std::size_t i = 0; i < rows.size() && i < 25; ++i)
            std::printf ("  %6.1f%% of real time, longest call %7.2f ms  %s\n", 100.0 * rows[i].ns * 1e-6 / std::max (1.0, audioMs),
                         rows[i].maxNs * 1e-6, rows[i].name.c_str());
        // the spikes: units whose single call took longest
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.maxNs > b.maxNs; });
        std::printf ("longest single calls:\n");
        for (std::size_t i = 0; i < rows.size() && i < 10; ++i)
            std::printf ("  %7.2f ms  %s\n", rows[i].maxNs * 1e-6, rows[i].name.c_str());
    }

    // round 190gn (A1): the keep-pitch samplers' pitch shifters after the render (made at build + taken from the stock)
    {
        int held = 0, channels = 0;
        for (const auto& i : state->instruments)
            if (i != nullptr && i->pitchShiftersHeld() > 0)
                held += i->pitchShiftersHeld(), ++channels;
        const auto* stock = state->shifterStock.get();
        std::printf ("pitch shifters: %d held by %d channels (%d from the stock, %d left in it, %d voices missed one)\n", held, channels,
                     stock != nullptr ? stock->handedOut() : 0, stock != nullptr ? stock->ready (0) + stock->ready (1) : 0,
                     stock != nullptr ? stock->missed() : 0);
        if (std::getenv ("LYNX_SHIFTER_LIST") != nullptr)
            for (std::size_t c = 0; c < state->instruments.size(); ++c)
                if (const auto& i = state->instruments[c]; i != nullptr && i->pitchShiftersHeld() > 0)
                    std::printf ("  shifters %2zu %-28s %d\n", c, song.channels[c].name.c_str(), i->pitchShiftersHeld());
    }

    if (pdcTrim > 0)
    {
        left.erase (left.begin(), left.begin() + (std::ptrdiff_t) pdcTrim);
        right.erase (right.begin(), right.begin() + (std::ptrdiff_t) pdcTrim);
        totalSamples = keptSamples;
    }

    // LYNX_RAW=path: also write the un-normalized float samples (L block then R block), for bit-exact comparisons
    if (const char* raw = std::getenv ("LYNX_RAW"); raw != nullptr)
    {
        std::ofstream r (raw, std::ios::binary);
        r.write ((const char*) left.data(), (std::streamsize) (left.size() * sizeof (float)));
        r.write ((const char*) right.data(), (std::streamsize) (right.size() * sizeof (float)));
    }

    // normalize the peak to -1 dBFS
    float peak = 0.0f;
    for (std::size_t i = 0; i < totalSamples; ++i)
        peak = std::max ({ peak, std::abs (left[i]), std::abs (right[i]) });
    std::printf ("peak before normalizing: %.4f\n", peak);

    if (peak > 0.0f)
    {
        const auto gain = 0.891f / peak;
        for (std::size_t i = 0; i < totalSamples; ++i)
        {
            left[i] *= gain;
            right[i] *= gain;
        }
    }

    writeWav (argv[2], left, right, sampleRate);
    std::printf ("written to %s\n", argv[2]);
    return 0;
}
