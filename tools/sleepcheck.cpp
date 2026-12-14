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
// Instruments (--inst, round 190yp): every native instrument (its default channel, and with --presets N that many of its
// FL presets) runs a note script twice, with the sleep off and on (fxsleep::enabled() switches the instruments' exact
// idle too), and the outputs must be the same in every bit (runInstrument has the script). Each line also gives the
// instructions per second after the stop (sleep off / on), the peak per second and from which second the output is
// exact zeros (an instrument can only sleep bit for bit where its output is +0.0f and its state no longer moves).
//
// usage: sleepcheck [--fl <FL Studio's Data folder>] [--settings N] [--only name[,name...]] [--rate R]
//                   [--inst [--quiet S] [--presets N]] [--long S]
// --long S: effects run runEffectLong's script (S seconds of silence while playing) instead of the standard one.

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

// --long S (round 190yp): a script with a silence longer than an effect's own buffer (Gross Beat records three bars
// at 10 BPM, 72 s), the transport following the tempo, a jump, a stop and a start, MIDI notes in the silence:
//   0 - 1 s          the programme, P, 120 BPM (playing)
//   1 - 1+S s        zeros, playing; at 1+S/2 settings P2 and 97 BPM; at 1+0.75 S a note on (key 62), at 1+0.8 S its off
//   1+S - 2+S        the programme, P2
//   2+S              the song position jumps 5 s back; the programme goes on to 2.5+S
//   2.5+S - 5.5+S    zeros, playing; 120 BPM from 4+S
//   5.5+S - 7.5+S    stopped (the position holds): zeros, the programme from 6.5+S to 7+S, zeros
//   7.5+S - 10.5+S   playing again from 2 s in: zeros, then the programme from 9.5+S, P
Out runEffectLong (const EffectSlot& slot, const EffectParams& p1, const EffectParams& p2, double rate, bool sleepOn, double S)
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
    const auto at = [&] (double sec) { return (std::int64_t) (sec * rate); };
    const auto total = at (10.5 + S);
    const std::vector<double> marks { 1.0, 1.0 + S / 2, 1.0 + 0.75 * S, 1.0 + 0.8 * S, 1.0 + S, 2.0 + S, 2.5 + S, 4.0 + S,
                                      5.5 + S, 6.5 + S, 7.0 + S, 7.5 + S, 9.5 + S };
    std::vector<float> l (512), r (512), sl (512), sr (512);
    fx->setSendOutput (sl.data(), sr.data());
    const auto before = fxsleep::skippedBlocks().load();
    std::int64_t pos = 0;
    int k = 0;
    double ticks = 0.0;
    bool jumped = false, noteOn = false, noteOff = false, restarted = false;
    while (pos < total)
    {
        auto n = sizes[k++ % (int) std::size (sizes)];
        for (const double mark : marks)
            if (const auto m = at (mark); pos < m && pos + n > m)
                n = (int) (m - pos);
        n = (int) std::min<std::int64_t> (n, total - pos);
        const auto t = (double) pos / rate;
        const bool stopped = t >= 5.5 + S && t < 7.5 + S;
        if (t >= 2.0 + S && ! jumped)
            ticks = std::max (0.0, ticks - 5.0 * 2.0 * 960.0), jumped = true;
        if (t >= 7.5 + S && ! restarted)
            ticks = 2.0 * 2.0 * 960.0, restarted = true;
        if (t >= 1.0 + 0.75 * S && ! noteOn)
            fx->midiNote (62, 100, 0), noteOn = true;
        if (t >= 1.0 + 0.8 * S && ! noteOff)
            fx->midiNote (62, 0, 0), noteOff = true;
        const bool sound = t < 1.0 || (t >= 1.0 + S && t < 2.5 + S) || (t >= 6.5 + S && t < 7.0 + S) || t >= 9.5 + S;
        if (sound)
            programme (rate, t, l.data(), r.data(), n);
        else
        {
            std::fill (l.begin(), l.begin() + n, 0.0f);
            std::fill (r.begin(), r.begin() + n, 0.0f);
        }
        std::fill (sl.begin(), sl.end(), 0.0f);
        std::fill (sr.begin(), sr.end(), 0.0f);
        const auto& p = (t >= 1.0 + S / 2 && t < 9.5 + S) ? p2 : p1;
        const double bpm = (t >= 1.0 + S / 2 && t < 4.0 + S) ? 97.0 : 120.0;
        fx->setPlaying (! stopped);
        fx->setSongPosition (ticks);
        fx->process (l.data(), r.data(), n, p, bpm);
        if (! stopped)
            ticks += (double) n * bpm / 60.0 * 960.0 / rate;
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
Song instrumentSong (const ChannelDef* channel, double beats)
{
    Song song;
    song.bpm = benchBpm;
    song.mixer = Song::defaultMixer (2);
    if (channel == nullptr) // (the empty song: the renderer's own cost)
        return song;
    auto ch = *channel;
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
    std::vector<long long> perSecond;   // instructions in each second after the stop
    std::vector<double> peak;           // peak |out| in each second after the stop
    std::vector<char> zero;             // 1: every sample of that second is +0.0f in both channels
    std::vector<float> l, r;
};

// Round 190yp: the script (blocks of changing odd sizes, as the effects'; every bit compared):
//   0 - 2 s       the song plays (chords + an 8th-note line)
//   2 s           stop; `quietSeconds` stopped, counted per second
//   2 + Q/2 s     a live note (key 60, 0.25 s) while stopped: a wake in the silence, then the silence again
//   2 + Q s       play again from the start for 1.5 s
//   then          stop, 1 s, a live chord (3 keys, 0.4 s), 2 s
InstRun runInstrument (const ChannelDef* ch, double rate, int quietSeconds, bool sleepOn)
{
    fxsleep::setEnabled (sleepOn);
    InstRun out;
    const RackState::SampleProvider provider = [] (const std::string& p) -> std::shared_ptr<const SampleData> { return tools::readWav (local (p)); };
    auto song = instrumentSong (ch, 64.0);
    auto state = RackState::build (song, nullptr, rate, provider);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, 2048);
    auto live = std::make_unique<LiveEventQueue>();
    static const int sizes[] = { 512, 333, 97, 256, 480, 128, 441, 64, 389 };
    std::vector<float> l (1024), r (1024);
    const auto tps = benchBpm / 60.0 * benchPpq / rate;
    double tick = 0.0;
    int k = 0;
    std::int64_t pos = 0;
    Counter counter;
    // renders up to `until` (samples from the start of the script); `counted`: per second after `from`
    auto run = [&] (std::int64_t until, bool on, std::int64_t from, bool counted) {
        while (pos < until)
        {
            const auto n = (int) std::min<std::int64_t> (sizes[k++ % (int) std::size (sizes)], until - pos);
            if (counted)
                counter.start();
            renderer->process (state.get(), on, tick, n, l.data(), r.data(), live.get(), nullptr);
            const auto v = counted ? counter.stop() : 0LL;
            tick += on ? n * tps : 0.0;
            if (counted)
            {
                const auto sec = (std::size_t) ((pos - from) / (std::int64_t) rate);
                if (out.perSecond.size() <= sec)
                {
                    out.perSecond.resize (sec + 1, 0);
                    out.peak.resize (sec + 1, 0.0);
                    out.zero.resize (sec + 1, 1);
                }
                out.perSecond[sec] += v;
                for (int i = 0; i < n; ++i)
                {
                    out.peak[sec] = std::max (out.peak[sec], (double) std::max (std::abs (l[(std::size_t) i]), std::abs (r[(std::size_t) i])));
                    std::uint32_t a, b;
                    std::memcpy (&a, &l[(std::size_t) i], 4);
                    std::memcpy (&b, &r[(std::size_t) i], 4);
                    if ((a | b) != 0)
                        out.zero[sec] = 0;
                }
            }
            out.l.insert (out.l.end(), l.begin(), l.begin() + n);
            out.r.insert (out.r.end(), r.begin(), r.begin() + n);
            pos += n;
        }
    };
    auto note = [&] (bool onNote, int key) {
        NoteEvent e;
        e.type = onNote ? NoteEvent::Type::on : NoteEvent::Type::off;
        e.channel = 0;
        e.key = key;
        e.velocity = onNote ? 0.8f : 0.0f;
        live->push (e);
    };
    const auto sec = [rate] (double s) { return (std::int64_t) std::llround (s * rate); };
    run (sec (2.0), true, 0, false);
    const auto stop = pos;
    const auto mid = stop + sec (quietSeconds / 2);
    run (mid, false, stop, true);
    note (true, 60);
    run (mid + sec (0.25), false, stop, true);
    note (false, 60);
    run (stop + sec (quietSeconds), false, stop, true);
    tick = 0.0;
    run (pos + sec (1.5), true, 0, false);
    run (pos + sec (1.0), false, 0, false);
    for (int key : { 57, 60, 64 })
        note (true, key);
    run (pos + sec (0.4), false, 0, false);
    for (int key : { 57, 60, 64 })
        note (false, key);
    run (pos + sec (2.0), false, 0, false);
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
    int quietSeconds = 12, presets = 0;
    double longSilence = 0.0;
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
        else if (a == "--presets") presets = std::max (0, std::atoi (next().c_str()));
        else if (a == "--long") longSilence = std::max (0.0, std::atof (next().c_str()));
    }
    const auto fl = flAccess (flData);
    int same = 0, differ = 0;
    if (instMode)
    {
        // the empty song's own cost per second (the renderer with no channel): a channel that sleeps costs about this
        {
            const auto empty = runInstrument (nullptr, rate, quietSeconds, true);
            std::printf ("empty | instr/sample per second after the stop:");
            for (const auto v : empty.perSecond)
                std::printf (" %.0f", (double) v / rate);
            std::printf ("\n");
        }
        for (const auto& e : natives::instrumentEngines())
        {
            if (! only.empty() && only.count (lower (e.name)) == 0)
                continue;
            // the engine's default channel, then `presets` of its FL presets spread over the folder (round 190yp)
            std::vector<std::pair<std::string, ChannelDef>> channels;
            if (auto c = natives::makeChannel (e.kind, fl))
                channels.emplace_back ("default", *c);
            if (presets > 0 && ! flData.empty())
            {
                const auto list = natives::presetCandidates (natives::presetFolderOf (e.kind), true, fl);
                const auto step = std::max<std::size_t> (1, list.size() / (std::size_t) presets);
                for (std::size_t i = step / 2; i < list.size() && (int) channels.size() <= presets; i += step)
                    if (auto c = natives::channelFromPresetFile (e.kind, list[i], fl))
                    {
                        auto name = fs::path (local (list[i])).stem().string();
                        std::replace (name.begin(), name.end(), ' ', '_');
                        channels.emplace_back (name, *c);
                    }
            }
            for (const auto& [preset, c] : channels)
            {
                const auto off = runInstrument (&c, rate, quietSeconds, false);
                const auto on = runInstrument (&c, rate, quietSeconds, true);
                const auto d = std::max (firstDiff (off.l, on.l), firstDiff (off.r, on.r));
                (d < 0 ? same : differ) += 1;
                std::string name = e.name;
                std::replace (name.begin(), name.end(), ' ', '_');
                std::printf ("inst %s %s %s", name.c_str(), preset.c_str(), d < 0 ? "same" : "DIFF");
                if (d >= 0)
                    std::printf (" @%.4f s", (double) d / rate);
                // the first second from which the output (sleep off) is +0.0f in every sample to the end of the silence,
                // except the live note's second and the one after it
                const auto q = (int) off.zero.size();
                int zeroFrom = q;
                for (int s = q - 1; s >= 0 && off.zero[(std::size_t) s]; --s)
                    zeroFrom = s;
                std::printf (" | zero-from %d of %d | instr/sample per second after the stop, off:", zeroFrom, q);
                for (const auto v : off.perSecond)
                    std::printf (" %.0f", (double) v / rate);
                std::printf (" | on:");
                for (const auto v : on.perSecond)
                    std::printf (" %.0f", (double) v / rate);
                std::printf (" | peak dB:");
                for (const auto v : off.peak)
                    std::printf (" %.0f", v > 0.0 ? 20.0 * std::log10 (v) : -999.0);
                std::printf (" | zero:");
                for (const auto z : off.zero)
                    std::printf ("%d", (int) z);
                std::printf ("\n");
                std::fflush (stdout);
            }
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
            const auto off = longSilence > 0.0 ? runEffectLong (*made, p1, p2, rate, false, longSilence) : runEffect (*made, p1, p2, rate, false);
            const auto on = longSilence > 0.0 ? runEffectLong (*made, p1, p2, rate, true, longSilence) : runEffect (*made, p1, p2, rate, true);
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
