// sleepcheck (round 190yf): the native effects' and instruments' sleep in silence, bit for bit (core/FxSleep.h).
//
// Each effect kind (made as nativebench makes it: natives::newEffect) runs a fixed script twice on fresh instances, with
// fxsleep off and on, and the two outputs (and any sent outputs) must hash the same, sample for sample:
//   0.0 - 2.5 s  zeros, settings P (the effect falls asleep after its hold)
//   2.5 - 4.0 s  zeros, settings P2 (a change in the silence), tempo 120 -> 97 at 2.6 s (glides and smoothers that
//                outlast the 1-s hold would freeze asleep: the sound at 4 s shows it)
//   4.0 - 5.0 s  the programme (kick, hats, a saw pad), settings P2
//   5.0 - 6.5 s  zeros (the tail runs: sound ended the clean state)
//   6.5 s        transport reset (reset: clean again)
//   6.5 - 9.0 s  zeros (asleep again)
//   9.0 - 9.7 s  the programme, settings P
// Blocks of changing odd sizes (control counters must not line up with them by chance). Setting 0 = the made slot's
// own values for P (P2 random), the others random P and P2. Lines: "fx <kind> <name> <setting> <same|DIFF @t s> <skipped>".
// Instruments (--inst): a note script (notes, 3 s of nothing, notes, transport reset, nothing, notes) the same way, for the
// instruments whose idle test changed in this round.
//
// usage: sleepcheck [--fl <FL Studio's Data folder>] [--settings N] [--only name[,name...]] [--rate R] [--inst [--quiet S]]

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>
#include <cxxabi.h>

#if defined(__x86_64__)
 #include <xmmintrin.h>
#endif

#include "core/Effects.h"
#include "core/FlpImport.h"
#include "core/FxSleep.h"
#include "core/NativeEngines.h"
#include "core/Song.h"
#include "core/Instruments.h"
#include "core/LiveEventQueue.h"
#include "core/RackRenderer.h"
#include "core/Scheduler.h"
#include "WavReader.h"

#if defined(__linux__)
 #include <linux/perf_event.h>
 #include <sys/ioctl.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif

namespace
{
using namespace lynx;
namespace fs = std::filesystem;

std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

std::vector<std::string> split (const std::string& s)
{
    std::vector<std::string> out;
    std::string cur;
    for (const auto c : s)
        if (c == ',') { out.push_back (cur); cur.clear(); }
        else cur += c;
    if (! cur.empty())
        out.push_back (cur);
    return out;
}

std::string local (std::string p)
{
    std::replace (p.begin(), p.end(), '\\', '/');
    return existingPathIgnoringCase (p);
}

natives::FlAccess flAccess (const std::string& data)
{
    natives::FlAccess fl;
    if (data.empty())
        return fl;
    fl.roots.data = fs::path (data).string();
    fl.roots.factoryData = fs::path (data).parent_path().string();
    fl.fileExists = [] (const std::string& p) { return fs::is_regular_file (local (p)); };
    fl.readFile = [] (const std::string& p) {
        std::ifstream f (local (p), std::ios::binary);
        return std::vector<std::uint8_t> { std::istreambuf_iterator<char> (f), {} };
    };
    fl.listPresets = [] (const std::string& folder) {
        std::vector<std::string> out;
        std::error_code ec;
        for (const auto& e : fs::recursive_directory_iterator (local (folder), ec))
            if (e.is_regular_file())
                out.push_back (e.path().string());
        std::sort (out.begin(), out.end());
        return out;
    };
    fl.saveEmbedded = [] (const std::vector<std::uint8_t>& wav, const std::string& name) {
        const auto path = (fs::temp_directory_path() / ("lynx-sleepcheck-" + std::to_string (wav.size()) + "-" + std::to_string (name.size()) + ".wav")).string();
        std::ofstream (path, std::ios::binary).write ((const char*) wav.data(), (std::streamsize) wav.size());
        return path;
    };
    return fl;
}

// the programme (nativebench's): a kick on the beat, 16th hats, a detuned saw chord, about -18 dBFS
void programme (double rate, double t0, float* l, float* r, int n)
{
    static const double chord[4] = { 130.81, 164.81, 196.0, 246.94 };
    for (int i = 0; i < n; ++i)
    {
        const auto t = t0 + (double) i / rate;
        const auto beat = std::fmod (t * 2.0, 1.0) / 2.0;
        const auto six = std::fmod (t * 8.0, 1.0) / 8.0;
        const auto kick = std::exp (-beat * 18.0) * std::sin (6.283185307179586 * (50.0 * beat + 2.2 * (1.0 - std::exp (-beat * 40.0))));
        auto seed = (std::uint32_t) (t * rate) * 2654435761u + 12345u;
        seed ^= seed >> 13;
        seed *= 1274126177u;
        const auto noise = (double) ((int) (seed >> 9) - (1 << 22)) / (double) (1 << 22);
        const auto hat = std::exp (-six * 160.0) * noise;
        double padL = 0.0, padR = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            padL += 2.0 * std::fmod (chord[k] * 0.997 * t, 1.0) - 1.0;
            padR += 2.0 * std::fmod (chord[k] * 1.003 * t, 1.0) - 1.0;
        }
        l[i] = (float) (0.45 * kick + 0.08 * hat + 0.012 * padL);
        r[i] = (float) (0.45 * kick + 0.07 * hat + 0.012 * padR);
    }
}

struct Out
{
    std::vector<float> l, r, sendL, sendR;
    std::uint64_t skipped = 0;
};

Out runEffect (const EffectSlot& slot, const EffectParams& p1, const EffectParams& p2, double rate, bool sleepOn)
{
    fxsleep::setEnabled (sleepOn);
    Out o;
    auto fx = makeEffect (slot);
    if (fx == nullptr)
        return o;
    fx->prepare (rate);
    fx->reset();
    fx->setPlaying (true);
    static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389 };
    const auto total = (std::int64_t) (9.7 * rate);
    std::vector<float> l (512), r (512), sl (512), sr (512);
    fx->setSendOutput (sl.data(), sr.data());
    const auto before = fxsleep::skippedBlocks().load();
    std::int64_t pos = 0;
    int k = 0;
    bool didReset = false;
    while (pos < total)
    {
        auto n = sizes[k++ % (int) std::size (sizes)];
        const auto t = (double) pos / rate;
        // blocks end on the script's marks (a reset or a change lands on a block start)
        for (const double mark : { 2.5, 3.5, 4.0, 5.0, 6.5, 9.0 })
            if (const auto at = (std::int64_t) (mark * rate); pos < at && pos + n > at)
                n = (int) (at - pos);
        n = (int) std::min<std::int64_t> (n, total - pos);
        if (t >= 6.5 && ! didReset)
        {
            fx->transportReset();
            didReset = true;
        }
        const bool sound = (t >= 4.0 && t < 5.0) || t >= 9.0;
        if (sound)
            programme (rate, t, l.data(), r.data(), n);
        else
        {
            std::fill (l.begin(), l.begin() + n, 0.0f);
            std::fill (r.begin(), r.begin() + n, 0.0f);
        }
        std::fill (sl.begin(), sl.end(), 0.0f);
        std::fill (sr.begin(), sr.end(), 0.0f);
        const auto& p = (t >= 2.5 && t < 6.5) ? p2 : p1;
        const double bpm = (t >= 2.6 && t < 6.5) ? 97.0 : 120.0;
        fx->setSongPosition (t * 120.0 / 60.0 * 960.0);
        fx->process (l.data(), r.data(), n, p, bpm);
        o.l.insert (o.l.end(), l.begin(), l.begin() + n);
        o.r.insert (o.r.end(), r.begin(), r.begin() + n);
        o.sendL.insert (o.sendL.end(), sl.begin(), sl.begin() + n);
        o.sendR.insert (o.sendR.end(), sr.begin(), sr.begin() + n);
        pos += n;
    }
    o.skipped = fxsleep::skippedBlocks().load() - before;
    return o;
}

// first sample whose bits differ (-1 = none)
long firstDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size())
        return 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::memcmp (&a[i], &b[i], 4) != 0)
            return (long) i;
    return -1;
}

// ---- instruments (--inst): instructions per second of a channel after its notes end, and its output with the round's
// instrument sleep off / on (fxsleep::enabled() switches it too)
struct Counter
{
#if defined(__linux__)
    int fd = -1;
    Counter()
    {
        perf_event_attr a {};
        a.type = PERF_TYPE_HARDWARE;
        a.size = sizeof (a);
        a.config = PERF_COUNT_HW_INSTRUCTIONS;
        a.disabled = 1;
        a.exclude_kernel = 1;
        a.exclude_hv = 1;
        fd = (int) syscall (SYS_perf_event_open, &a, 0, -1, -1, 0);
    }
    ~Counter() { if (fd >= 0) close (fd); }
    void start() { if (fd >= 0) { ioctl (fd, PERF_EVENT_IOC_RESET, 0); ioctl (fd, PERF_EVENT_IOC_ENABLE, 0); } }
    long long stop()
    {
        long long v = 0;
        if (fd >= 0) { ioctl (fd, PERF_EVENT_IOC_DISABLE, 0); if (::read (fd, &v, sizeof (v)) != (ssize_t) sizeof (v)) v = 0; }
        return v;
    }
#else
    void start() {}
    long long stop() { return 0; }
#endif
};

constexpr double benchBpm = 120.0;
constexpr int benchPpq = 960;

Note benchNote (double beat, double beats, int key, float velocity)
{
    Note n;
    n.channel = 0;
    n.start = (std::int64_t) (beat * benchPpq);
    n.length = (std::int64_t) (beats * benchPpq);
    n.key = key;
    n.velocity = velocity;
    return n;
}

// nativebench's instrument song: chords + an 8th-note line
Song instrumentSong (const ChannelDef& channel, double beats)
{
    Song song;
    song.bpm = benchBpm;
    song.mixer = Song::defaultMixer (2);
    auto ch = channel;
    ch.mixerTrack = 1;
    song.channels.push_back (ch);
    auto& p = song.patterns.emplace_back();
    p.name = "Bench";
    const int roots[4] = { 48, 45, 41, 43 };
    for (int bar = 0; bar * 4 < (int) beats; ++bar)
    {
        const auto root = roots[bar % 4];
        for (int k : { 0, 4, 7, 11 })
            p.notes.push_back (benchNote (bar * 4, 3.5, root + k, 0.75f));
        for (int e = 0; e < 8; ++e)
            p.notes.push_back (benchNote (bar * 4 + e * 0.5, 0.4, root + 12 + (e * 5) % 12, 0.8f));
    }
    Clip clip;
    clip.pattern = 0;
    clip.start = 0;
    clip.length = (std::int64_t) (beats * benchPpq);
    song.playlist.push_back (clip);
    song.mode = PlayMode::song;
    return song;
}

struct InstRun
{
    std::vector<long long> perSecond; // instructions in each second after the stop
    std::vector<float> l, r;
};

// 2 s playing, `quietSeconds` stopped (counted per second), then 1.5 s playing again from the start
InstRun runInstrument (const ChannelDef& ch, double rate, int block, int quietSeconds, bool sleepOn)
{
    fxsleep::setEnabled (sleepOn);
    InstRun out;
    const RackState::SampleProvider provider = [] (const std::string& p) -> std::shared_ptr<const SampleData> { return tools::readWav (local (p)); };
    auto song = instrumentSong (ch, 64.0);
    auto state = RackState::build (song, nullptr, rate, provider);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, 2048);
    auto live = std::make_unique<LiveEventQueue>();
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    const auto tps = benchBpm / 60.0 * benchPpq / rate;
    double tick = 0.0;
    auto play = [&] (bool on) {
        renderer->process (state.get(), on, tick, block, l.data(), r.data(), live.get(), nullptr);
        tick += on ? block * tps : 0.0;
        out.l.insert (out.l.end(), l.begin(), l.end());
        out.r.insert (out.r.end(), r.begin(), r.end());
    };
    const auto perSec = (int) std::lround (rate / block);
    for (int b = 0; b < 2 * perSec; ++b)
        play (true);
    Counter counter;
    for (int s = 0; s < quietSeconds; ++s)
    {
        long long sum = 0;
        for (int b = 0; b < perSec; ++b)
        {
            counter.start();
            play (false);
            sum += counter.stop();
        }
        out.perSecond.push_back (sum);
    }
    tick = 0.0;
    for (int b = 0; b < (int) (1.5 * perSec); ++b)
        play (true);
    return out;
}
} // namespace

int main (int argc, char** argv)
{
#if defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040u); // FTZ + DAZ, as LYNX's audio threads
#endif
    std::string flData;
    int settings = 4;
    double rate = 48000.0;
    std::set<std::string> only;
    bool instMode = false, typesMode = false;
    int quietSeconds = 12;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--fl") flData = next();
        else if (a == "--settings") settings = std::max (1, std::atoi (next().c_str()));
        else if (a == "--rate") rate = std::atof (next().c_str());
        else if (a == "--only") for (const auto& n : split (next())) only.insert (lower (n));
        else if (a == "--inst") instMode = true;
        else if (a == "--types") typesMode = true;
        else if (a == "--quiet") quietSeconds = std::max (1, std::atoi (next().c_str()));
    }
    const auto fl = flAccess (flData);
    int same = 0, differ = 0;
    if (instMode)
    {
        // the empty song's own cost per second (the renderer with no channel), taken off each instrument's
        ChannelDef none;
        none.instrument = InstrumentKind::synth;
        for (const auto& e : natives::instrumentEngines())
        {
            if (! only.empty() && only.count (lower (e.name)) == 0)
                continue;
            auto c = natives::makeChannel (e.kind, fl);
            if (! c)
                continue;
            const auto off = runInstrument (*c, rate, 512, quietSeconds, false);
            const auto on = runInstrument (*c, rate, 512, quietSeconds, true);
            const auto d = std::max (firstDiff (off.l, on.l), firstDiff (off.r, on.r));
            (d < 0 ? same : differ) += 1;
            std::printf ("inst %s %s", e.name, d < 0 ? "same" : "DIFF");
            if (d >= 0)
                std::printf (" @%.4f s", (double) d / rate);
            std::printf (" | instr/sample per second after the stop, off:");
            for (const auto v : off.perSecond)
                std::printf (" %.0f", (double) v / rate);
            std::printf (" | on:");
            for (const auto v : on.perSecond)
                std::printf (" %.0f", (double) v / rate);
            std::printf ("\n");
            std::fflush (stdout);
        }
        fxsleep::setEnabled (true);
        std::printf ("DONE same %d differ %d\n", same, differ);
        return differ == 0 ? 0 : 1;
    }
    static const std::set<EffectKind> skippedKinds { EffectKind::plugin, EffectKind::parallel, EffectKind::hardwareInsert };
    for (int kindIndex = 0; kindIndex <= (int) lastEffectKind; ++kindIndex)
    {
        const auto kind = (EffectKind) kindIndex;
        if (skippedKinds.count (kind) != 0)
            continue;
        const auto name = std::string (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
        if (! only.empty() && only.count (lower (name)) == 0)
            continue;
        auto made = natives::newEffect (kind, fl, 120.0);
        if (! made)
            continue;
        if (typesMode) // the class each kind is made as (which code a kind's sleep runs in)
        {
            auto fx = makeEffect (*made);
            int status = 0;
            char* d = fx != nullptr ? abi::__cxa_demangle (typeid (*fx).name(), nullptr, nullptr, &status) : nullptr;
            std::printf ("type %d %s %s\n", kindIndex, name.c_str(), d != nullptr ? d : "?");
            std::free (d);
            continue;
        }
        const auto& info = effectInfo (kind);
        std::uint32_t seed = 2463534242u + (std::uint32_t) kindIndex * 7919u;
        auto random = [&] (EffectParams p) {
            for (std::size_t q = 0; q < p.size() && q < info.params.size(); ++q)
            {
                seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
                p[q] = (float) (seed >> 8) / (float) (1u << 24);
            }
            return p;
        };
        for (int s = 0; s < settings; ++s)
        {
            const auto p1 = s == 0 ? made->params : random (made->params);
            const auto p2 = random (made->params);
            const auto off = runEffect (*made, p1, p2, rate, false);
            const auto on = runEffect (*made, p1, p2, rate, true);
            const auto d = std::max ({ firstDiff (off.l, on.l), firstDiff (off.r, on.r), firstDiff (off.sendL, on.sendL), firstDiff (off.sendR, on.sendR) });
            const auto ok = d < 0;
            (ok ? same : differ) += 1;
            if (ok)
                std::printf ("fx %d %s %d same %llu\n", kindIndex, name.c_str(), s, (unsigned long long) on.skipped);
            else
                std::printf ("fx %d %s %d DIFF @%.4f s %llu\n", kindIndex, name.c_str(), s, (double) d / rate, (unsigned long long) on.skipped);
            std::fflush (stdout);
        }
    }
    fxsleep::setEnabled (true);
    std::printf ("DONE same %d differ %d\n", same, differ);
    return differ == 0 ? 0 : 1;
}
