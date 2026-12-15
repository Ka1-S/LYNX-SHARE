// genrender (round 190wi, audit 0.1.35 Wave 0): renders any LYNX instrument offline, as the Channel Rack plays it.
//
// One renderer for every instrument item of the audit (protocol A.md §6): a one-channel song (the engine on insert 1)
// is rendered through RackRenderer as nativebench / perfbench do (one thread, live quality, flush-to-zero), with a note
// script, an optional preset state, parameter values and parameter sweeps (automation clips).
//
//   genrender <engine name | kind index> [options] <out.wav>
//     --fl <FL Data folder>         FL Studio's Data folder (the engines that read FL's files; presets)
//     --state <file|default>        the instrument's state: an FL preset (.fst; Toxic .tbio, GMS .gmsynth, Morphine .mrp)
//                                   loaded as the Browser opens one (natives::channelFromAnyPreset), or the engine's
//                                   default (default: FL's Default preset where the engine starts from one)
//     --notes <script.json | builtin:NAME>   the notes (default builtin:chordline). Built-ins:
//          chordline  a C-major-7 chord 2 beats + an 8-note line an octave up, twice (120 BPM, 4 s)
//          single     C4, 2 s
//          keys       C1, C2 … C7, each 1 s on + 0.5 s off (tuning / aliasing per octave)
//          velocity   C4 at velocity 8, 16 … 128, 0.5 s on + 0.25 s off (velocity law)
//          steal      32 notes 50 ms apart, each held 1 s (voice stealing / retrigger clicks)
//          sustain    C3 + C4 + C5 held 4 s, then 2 s of release
//       script JSON: {"bpm":120, "seconds":6, "notes":[{"t":0.0, "len":0.5, "key":60, "vel":100}, …]} (seconds, vel 1–128)
//     --set <i>=<v>                 editor control i (the engine's parameter number) to the normalized value v (0…1 of
//                                   the control's range); repeatable
//     --automate <i>:<from>:<to>:<seconds>   an automation clip on parameter i, a ramp from → to (normalized) over
//                                   <seconds> from the start (the zipper / smoothing probe); repeatable
//     --rate <hz>                   sample rate (default 48000)        --block <n>   block size (default 512)
//     --seconds <s>                 render length (default: the script's length + 2 s of tail)
//     --events <out.json>           also write the note events the script played (time in samples, key, velocity)
//     --list                        print every engine (kind index, name, available here) and exit
//     --params                      print the engine's editor controls (index, name, range, value) and exit
// Output: 32-bit float stereo WAV, and beside it <out>.json: engine, kind, rate, block, state, notes, seconds, peak_db,
// rms_db, tail_s (time from the last note-off until the output stays below −60 dB of its peak), nan, inf, dc_db,
// instructions (Linux perf counters, the whole render; −1 elsewhere), instr_per_sample, notes_played, params.
// Build: CMake target `genrender` (LYNX_BUILD_TOOLS), or scripts/build-local.sh's tool line.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#if defined(__linux__)
 #include <linux/perf_event.h>
 #include <sys/ioctl.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif
#if defined(__x86_64__)
 #include <xmmintrin.h>
#endif

#include "CtlAudit.h"
#include "WavReader.h"
#include "core/Instruments.h"
#include "core/LiveEventQueue.h"
#include "core/NativeEngines.h"
#include "core/RackRenderer.h"
#include "core/Scheduler.h"

namespace
{
using namespace lynx;
namespace fs = std::filesystem;

struct InstructionCounter
{
#if defined(__linux__)
    int fd = -1;
    InstructionCounter()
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
    ~InstructionCounter()
    {
        if (fd >= 0)
            close (fd);
    }
    void start() { if (fd >= 0) { ioctl (fd, PERF_EVENT_IOC_RESET, 0); ioctl (fd, PERF_EVENT_IOC_ENABLE, 0); } }
    void stop() { if (fd >= 0) ioctl (fd, PERF_EVENT_IOC_DISABLE, 0); }
    long long read()
    {
        long long v = -1;
        if (fd >= 0 && ::read (fd, &v, sizeof (v)) != (ssize_t) sizeof (v))
            v = -1;
        return v;
    }
#else
    void start() {}
    void stop() {}
    long long read() { return -1; }
#endif
};

std::string lower (std::string s)
{
    for (auto& ch : s)
        ch = (char) std::tolower ((unsigned char) ch);
    return s;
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
        static int made = 0; // (portable: no getpid; one genrender process writes few of these)
        const auto path = (fs::temp_directory_path() / ("lynx-genrender-" + std::to_string ((long long) std::hash<std::string> {} (name) % 100000) + "-"
                                                        + std::to_string (++made) + "-" + std::to_string (wav.size()) + ".wav")).string();
        std::ofstream (path, std::ios::binary).write ((const char*) wav.data(), (std::streamsize) wav.size());
        return path;
    };
    return fl;
}

struct ScriptNote
{
    double t = 0.0, len = 0.5;
    int key = 60;
    double vel = 100.0;
};

struct Script
{
    double bpm = 120.0, seconds = 0.0;
    std::vector<ScriptNote> notes;
};

Script builtin (const std::string& name)
{
    Script s;
    auto add = [&] (double t, double len, int key, double vel) { s.notes.push_back ({ t, len, key, vel }); };
    if (name == "single")
        add (0.0, 2.0, 60, 100);
    else if (name == "keys")
        for (int o = 0; o < 7; ++o)
            add (o * 1.5, 1.0, 24 + 12 * o, 100);
    else if (name == "velocity")
        for (int v = 8, k = 0; v <= 128; v += 8, ++k)
            add (k * 0.75, 0.5, 60, v);
    else if (name == "steal")
        for (int k = 0; k < 32; ++k)
            add (k * 0.05, 1.0, 48 + (k * 7) % 24, 100);
    else if (name == "sustain")
        for (int key : { 48, 60, 72 })
            add (0.0, 4.0, key, 100);
    else if (name == "chordline")
        for (int bar = 0; bar < 2; ++bar)
        {
            const auto t0 = bar * 2.0; // 4 beats at 120 BPM
            for (int k : { 0, 4, 7, 11 })
                add (t0, 1.0, 48 + k, 96);
            for (int e = 0; e < 8; ++e)
                add (t0 + e * 0.25, 0.2, 60 + (e * 5) % 12, 102);
        }
    else
        return {};
    for (const auto& n : s.notes)
        s.seconds = std::max (s.seconds, n.t + n.len);
    return s;
}

// a minimal reader of the script JSON (numbers in flat objects): {"bpm":…, "seconds":…, "notes":[{…},…]}
double numberAfter (const std::string& text, std::size_t from, std::size_t to, const char* key, double fallback)
{
    const auto k = "\"" + std::string (key) + "\"";
    auto p = text.find (k, from);
    if (p == std::string::npos || p >= to)
        return fallback;
    p = text.find (':', p + k.size());
    if (p == std::string::npos || p >= to)
        return fallback;
    return std::strtod (text.c_str() + p + 1, nullptr);
}

std::optional<Script> readScript (const std::string& path)
{
    std::ifstream f (path);
    if (! f)
        return std::nullopt;
    std::stringstream ss;
    ss << f.rdbuf();
    const auto text = ss.str();
    Script s;
    const auto notesAt = text.find ("\"notes\"");
    const auto head = notesAt == std::string::npos ? text.size() : notesAt;
    s.bpm = numberAfter (text, 0, head, "bpm", 120.0);
    s.seconds = numberAfter (text, 0, head, "seconds", 0.0);
    if (notesAt != std::string::npos)
    {
        auto p = text.find ('[', notesAt);
        const auto end = text.find (']', p);
        while (p != std::string::npos && p < end)
        {
            const auto open = text.find ('{', p);
            if (open == std::string::npos || open > end)
                break;
            const auto close = text.find ('}', open);
            ScriptNote n;
            n.t = numberAfter (text, open, close, "t", 0.0);
            n.len = numberAfter (text, open, close, "len", 0.5);
            n.key = (int) numberAfter (text, open, close, "key", 60);
            n.vel = numberAfter (text, open, close, "vel", 100);
            s.notes.push_back (n);
            p = close + 1;
        }
    }
    for (const auto& n : s.notes)
        s.seconds = std::max (s.seconds, n.t + n.len);
    return s;
}

struct Engine
{
    std::string name;
    InstrumentKind kind;
    bool native = false;
};

std::vector<Engine> engines()
{
    std::vector<Engine> out {
        { "LYNX Synth", InstrumentKind::synth, false }, { "Kick", InstrumentKind::kick, false }, { "Snare", InstrumentKind::snare, false },
        { "Hat", InstrumentKind::hat, false }, { "Clap", InstrumentKind::clap, false }, { "Fruity DrumSynth Live", InstrumentKind::drumsynth, false },
    };
    for (const auto& e : natives::instrumentEngines())
        out.push_back ({ e.name, e.kind, true });
    return out;
}

std::optional<Engine> findEngine (const std::string& arg)
{
    const auto all = engines();
    char* endp = nullptr;
    const auto index = std::strtol (arg.c_str(), &endp, 10);
    if (endp != nullptr && *endp == 0 && ! arg.empty())
    {
        for (const auto& e : all)
            if ((int) e.kind == (int) index)
                return e;
        return Engine { "kind " + arg, (InstrumentKind) index, false };
    }
    for (const auto& e : all)
        if (lower (e.name) == lower (arg))
            return e;
    std::optional<Engine> part;
    for (const auto& e : all)
        if (lower (e.name).find (lower (arg)) != std::string::npos)
        {
            if (part)
                return std::nullopt; // ambiguous
            part = e;
        }
    return part;
}

std::optional<ChannelDef> makeChannel (const Engine& e, const std::string& state, const natives::FlAccess& fl, std::string& error)
{
    if (! state.empty() && state != "default")
    {
        auto c = natives::channelFromAnyPreset (state, fs::path (state).stem().string(), fl);
        if (! c)
            error = "the preset could not be loaded (not a generator LYNX plays natively, or unreadable): " + state;
        else if (c->instrument != e.kind)
            std::fprintf (stderr, "note: the preset belongs to kind %d, not %d (%s): rendering the preset's engine\n", (int) c->instrument, (int) e.kind,
                          e.name.c_str());
        return c;
    }
    if (e.native)
    {
        auto c = natives::makeChannel (e.kind, fl);
        if (! c)
            error = "the engine can't be made here (needs FL Studio's files: --fl <Data>)";
        return c;
    }
    ChannelDef c;
    c.name = e.name;
    c.instrument = e.kind;
    return c;
}

void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int rate)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
    const auto frames = (std::uint32_t) l.size();
    const auto bytes = frames * 8u;
    f.write ("RIFF", 4);
    u32 (36 + bytes);
    f.write ("WAVEfmt ", 8);
    u32 (16);
    u16 (3);
    u16 (2);
    u32 ((std::uint32_t) rate);
    u32 ((std::uint32_t) rate * 8u);
    u16 (8);
    u16 (32);
    f.write ("data", 4);
    u32 (bytes);
    for (std::uint32_t i = 0; i < frames; ++i)
    {
        f.write ((const char*) &l[i], 4);
        f.write ((const char*) &r[i], 4);
    }
}

std::string jsonText (const std::string& s)
{
    std::string o = "\"";
    for (const auto ch : s)
    {
        if (ch == '"' || ch == '\\')
            o += '\\';
        if ((unsigned char) ch < 0x20)
        {
            char b[8];
            std::snprintf (b, sizeof (b), "\\u%04x", ch);
            o += b;
            continue;
        }
        o += ch;
    }
    return o + "\"";
}

std::string num (double v)
{
    if (! std::isfinite (v))
        return "null";
    char b[64];
    std::snprintf (b, sizeof (b), "%.6g", v);
    return b;
}

int usage()
{
    std::fprintf (stderr, "usage: genrender <engine name | kind index> [--fl <FL Data>] [--state <preset|default>] [--notes <script.json|builtin:NAME>]\n"
                          "                 [--set i=v]... [--automate i:from:to:seconds]... [--rate R] [--block B] [--seconds S] [--events out.json] <out.wav>\n"
                          "       genrender --list [--fl <FL Data>]        genrender <engine> --params [--fl <FL Data>] [--state <preset>]\n"
                          "builtin note scripts: chordline (default), single, keys, velocity, steal, sustain\n");
    return 2;
}
} // namespace

int main (int argc, char** argv)
{
#if defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040u); // FTZ + DAZ, as LYNX's audio threads
#endif
    std::string engineArg, flData, state, notesArg = "builtin:chordline", out, eventsPath;
    std::vector<std::pair<int, float>> sets;
    struct Ramp
    {
        int param;
        float from, to;
        double seconds;
    };
    std::vector<Ramp> ramps;
    double rate = 48000.0, seconds = -1.0;
    int block = 512;
    bool list = false, params = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--fl")
            flData = next();
        else if (a == "--state")
            state = next();
        else if (a == "--notes")
            notesArg = next();
        else if (a == "--set")
        {
            const auto v = next();
            const auto eq = v.find ('=');
            if (eq == std::string::npos)
                return usage();
            sets.push_back ({ std::atoi (v.substr (0, eq).c_str()), (float) std::atof (v.substr (eq + 1).c_str()) });
        }
        else if (a == "--automate")
        {
            const auto v = next();
            Ramp r {};
            if (std::sscanf (v.c_str(), "%d:%f:%f:%lf", &r.param, &r.from, &r.to, &r.seconds) != 4)
                return usage();
            ramps.push_back (r);
        }
        else if (a == "--rate")
            rate = std::atof (next().c_str());
        else if (a == "--block")
            block = std::max (1, std::atoi (next().c_str()));
        else if (a == "--seconds")
            seconds = std::atof (next().c_str());
        else if (a == "--events")
            eventsPath = next();
        else if (a == "--list")
            list = true;
        else if (a == "--params")
            params = true;
        else if (a == "-h" || a == "--help")
            return usage();
        else if (engineArg.empty() && ! list)
            engineArg = a;
        else
            out = a;
    }
    const auto fl = flAccess (flData);
    ctlaudit::flAccess = &fl;
    if (list)
    {
        for (const auto& e : engines())
        {
            const auto* ie = natives::instrumentEngine (e.kind);
            const auto avail = ! e.native || (ie != nullptr && natives::available (*ie, fl));
            std::printf ("%d\t%s\t%s\n", (int) e.kind, e.name.c_str(), avail ? "available" : "needs FL Studio");
        }
        return 0;
    }
    if (engineArg.empty() || (out.empty() && ! params))
        return usage();
    const auto engine = findEngine (engineArg);
    if (! engine)
    {
        std::fprintf (stderr, "genrender: no engine '%s' (or ambiguous: genrender --list)\n", engineArg.c_str());
        return 2;
    }
    std::string error;
    auto channel = makeChannel (*engine, state, fl, error);
    if (! channel)
    {
        std::fprintf (stderr, "genrender: %s\n", error.c_str());
        return 3;
    }
    if (const char* rv = std::getenv ("LYNX_CHANNEL_REV_SET")) // (round 190zj: an A/B of one engine's revisions on the same build)
        channel->engineRev = std::atoi (rv);
    const auto controls = ctlaudit::editorControls (*channel);
    if (params)
    {
        for (const auto& k : controls)
        {
            const auto v = k.get ? k.get (*channel) : std::nullopt;
            std::printf ("%d\t%s\t%g\t%g\t%s\n", k.index, k.name.c_str(), k.low, k.high, v ? num (*v).c_str() : "-");
        }
        return 0;
    }
    for (const auto& [index, value] : sets)
    {
        auto done = false;
        for (const auto& k : controls)
            if (k.index == index && k.set)
            {
                done = k.set (*channel, k.low + (k.high - k.low) * std::clamp (value, 0.0f, 1.0f));
                break;
            }
        if (! done)
            std::fprintf (stderr, "genrender: --set %d: no such editor control (genrender %s --params)\n", index, engineArg.c_str());
    }
    Script script;
    if (notesArg.rfind ("builtin:", 0) == 0)
        script = builtin (notesArg.substr (8));
    else if (auto s = readScript (notesArg))
        script = *s;
    if (script.notes.empty())
    {
        std::fprintf (stderr, "genrender: no notes in '%s'\n", notesArg.c_str());
        return 2;
    }
    if (seconds <= 0.0)
        seconds = script.seconds + 2.0;

    Song song;
    song.bpm = script.bpm;
    song.mixer = Song::defaultMixer (2);
    channel->mixerTrack = 1;
    song.channels.push_back (*channel);
    auto& pattern = song.patterns.emplace_back();
    pattern.name = "genrender";
    const auto ticksPerSecond = script.bpm / 60.0 * ppq;
    double lastOff = 0.0;
    for (const auto& n : script.notes)
    {
        Note note;
        note.channel = 0;
        note.start = (std::int64_t) std::llround (n.t * ticksPerSecond);
        note.length = std::max<std::int64_t> (1, (std::int64_t) std::llround (n.len * ticksPerSecond));
        note.key = std::clamp (n.key, 0, 131);
        note.velocity = (float) std::clamp (n.vel / 128.0, 0.0, 1.0);
        pattern.notes.push_back (note);
        lastOff = std::max (lastOff, n.t + n.len);
    }
    const auto songTicks = (std::int64_t) std::ceil ((seconds + 1.0) * ticksPerSecond);
    Clip clip;
    clip.pattern = 0;
    clip.start = 0;
    clip.length = songTicks;
    song.playlist.push_back (clip);
    for (std::size_t k = 0; k < ramps.size(); ++k)
    {
        Automation a;
        a.name = "p" + std::to_string (ramps[k].param);
        a.target.kind = AutomationTargetKind::channelParam;
        a.target.index = 0;
        a.target.param = ramps[k].param;
        AutomationPoint p0, p1, p2;
        p0.tick = 0;
        p0.value = std::clamp (ramps[k].from, 0.0f, 1.0f);
        p1.tick = std::max<std::int64_t> (1, (std::int64_t) std::llround (ramps[k].seconds * ticksPerSecond));
        p1.value = std::clamp (ramps[k].to, 0.0f, 1.0f);
        p2.tick = songTicks;
        p2.value = p1.value;
        a.points.push_back (p0);
        a.points.push_back (p1);
        a.points.push_back (p2);
        song.automations.push_back (a);
        Clip ac;
        ac.kind = ClipKind::automation;
        ac.automation = (int) song.automations.size() - 1;
        ac.track = 1 + (int) k;
        ac.start = 0;
        ac.length = songTicks;
        song.playlist.push_back (ac);
    }
    song.mode = PlayMode::song;

    const RackState::SampleProvider provider = [] (const std::string& p) -> std::shared_ptr<const SampleData> { return tools::readWav (local (p)); };
    auto rack = RackState::build (song, nullptr, rate, provider);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, std::max (2048, block));
    auto live = std::make_unique<LiveEventQueue>();
    const auto tps = ticksPerSample (script.bpm, rate);
    const auto total = (std::size_t) std::ceil (seconds * rate);
    std::vector<float> outL, outR, l ((std::size_t) block), r ((std::size_t) block);
    outL.reserve (total + (std::size_t) block);
    outR.reserve (total + (std::size_t) block);
    double tick = 0.0;
    InstructionCounter counter;
    long long instructions = 0;
    while (outL.size() < total)
    {
        counter.start();
        renderer->process (rack.get(), true, tick, block, l.data(), r.data(), live.get(), nullptr);
        counter.stop();
        const auto n = counter.read();
        instructions = (n < 0 || instructions < 0) ? -1 : instructions + n;
        tick += block * tps;
        outL.insert (outL.end(), l.begin(), l.end());
        outR.insert (outR.end(), r.begin(), r.end());
    }
    outL.resize (total);
    outR.resize (total);

    // statistics
    double peak = 0.0, sum = 0.0, dcL = 0.0, dcR = 0.0;
    long nans = 0, infs = 0;
    for (std::size_t i = 0; i < total; ++i)
        for (const auto v : { outL[i], outR[i] })
        {
            if (std::isnan (v))
                ++nans;
            else if (std::isinf (v))
                ++infs;
            else
            {
                peak = std::max (peak, (double) std::fabs (v));
                sum += (double) v * v;
            }
        }
    for (std::size_t i = 0; i < total; ++i)
    {
        dcL += std::isfinite (outL[i]) ? outL[i] : 0.0f;
        dcR += std::isfinite (outR[i]) ? outR[i] : 0.0f;
    }
    const auto db = [] (double v) { return 20.0 * std::log10 (std::max (v, 1e-12)); };
    const auto rmsV = total > 0 ? std::sqrt (sum / (2.0 * (double) total)) : 0.0;
    const auto dc = total > 0 ? std::max (std::fabs (dcL), std::fabs (dcR)) / (double) total : 0.0;
    // tail: from the last note-off until the output stays below -60 dB of the peak (10 ms windows)
    double tail = -1.0;
    if (peak > 0.0)
    {
        const auto limit = peak * 0.001;
        const auto win = std::max<std::size_t> (1, (std::size_t) (0.01 * rate));
        std::size_t lastLoud = 0;
        for (std::size_t s = 0; s < total; s += win)
        {
            double m = 0.0;
            for (std::size_t i = s; i < std::min (total, s + win); ++i)
                m = std::max (m, (double) std::max (std::fabs (outL[i]), std::fabs (outR[i])));
            if (m > limit)
                lastLoud = std::min (total, s + win);
        }
        tail = std::max (0.0, (double) lastLoud / rate - lastOff);
        if (lastLoud >= total)
            tail = -2.0; // still sounding at the end of the render
    }
    writeWav (out, outL, outR, (int) rate);
    auto jsonPath = fs::path (out);
    jsonPath.replace_extension (".json");
    std::ofstream j (jsonPath);
    j << "{\"engine\":" << jsonText (engine->name) << ",\"kind\":" << (int) channel->instrument << ",\"rate\":" << num (rate) << ",\"block\":" << block
      << ",\"state\":" << jsonText (state.empty() ? "default" : state) << ",\"notes\":" << jsonText (notesArg) << ",\"seconds\":" << num (seconds)
      << ",\"peak_db\":" << num (db (peak)) << ",\"rms_db\":" << num (db (rmsV)) << ",\"tail_s\":" << num (tail) << ",\"nan\":" << nans << ",\"inf\":" << infs
      << ",\"dc_db\":" << num (db (dc)) << ",\"instructions\":" << instructions << ",\"instr_per_sample\":"
      << num (instructions >= 0 && total > 0 ? (double) instructions / (double) total : -1.0) << ",\"notes_played\":" << script.notes.size()
      << ",\"params\":" << controls.size() << ",\"sets\":" << sets.size() << ",\"ramps\":" << ramps.size() << "}\n";
    if (! eventsPath.empty())
    {
        std::ofstream e (eventsPath);
        e << "{\"rate\":" << num (rate) << ",\"events\":[";
        for (std::size_t k = 0; k < script.notes.size(); ++k)
        {
            const auto& n = script.notes[k];
            e << (k ? "," : "") << "{\"on\":" << (long long) std::llround (n.t * rate) << ",\"off\":" << (long long) std::llround ((n.t + n.len) * rate)
              << ",\"key\":" << n.key << ",\"vel\":" << num (n.vel) << "}";
        }
        e << "]}\n";
    }
    std::printf ("genrender: %s (kind %d), %zu notes, %.2f s at %.0f Hz / %d, peak %.1f dB, rms %.1f dB, tail %.2f s%s -> %s\n", engine->name.c_str(),
                 (int) channel->instrument, script.notes.size(), seconds, rate, block, db (peak), db (rmsV), tail, peak < 1e-6 ? " SILENT" : "", out.c_str());
    return nans + infs > 0 ? 4 : 0;
}
