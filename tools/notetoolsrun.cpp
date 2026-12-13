// notetoolsrun (round 190wi, audit 0.1.35 Wave 0, protocol D.md §5): one Piano roll note tool applied to a fixture of
// notes, headless, through the same core functions the Piano roll calls (core/NoteTools.h, core/PianoRollTools.h). The
// LYNX side of scripts/audit/audit-notetools.py, which compares the result with FL's captured output of the same tool.
//
//   notetoolsrun --list
//   notetoolsrun <fixture.json> <tool> [--set key=value]... <out.json>
// fixture / out: {"ppq":96, "bpm":120, "notes":[{"t":0, "len":96, "key":60, "vel":100, "pan":64, "channel":0}, …]}
//   t / len in the fixture's ticks (ppq, default 96 = FL's), vel 0…128 (FL's scale; 100 = LYNX's 0.78), pan 0…128.
//   The notes are converted to LYNX's 960 PPQ, the tool runs on all of them (selected), and the result is written back
//   in the fixture's ppq (rounded) with "t_exact" / "len_exact" (unrounded) beside.
// Tools and their keys (defaults = the tool's own defaults):
//   strum        spread (ticks @ppq), curve, velstep, downward, alternate, keepends
//   arpeggiate   step (ticks), gate, direction (0 up 1 down 2 updown 3 downup), octaves
//   flip         horizontal (1), vertical (0), preservestarts (0)
//   randomise    velocity, pan, finepitch, modx, mody, release, timing (ticks), length, bipolar (1), seed (1)
//   limit        low, high, minvel, maxvel, root, scale (index), snap (0 above 1 under 2 alternate), wrap, transpose
//   humanize     timing (ticks), velocity, length, softer (1), seed (1)
//   repeat       rate (ticks), gate, decay, pitchstep
//   quantize     step (ticks, default 1/16), swing, start (0.5), duration (0.5), sensitivity (36), durationmode (0)
//   chop         step (ticks: the chopping grid), timemul (4), absolute (1), group (0)
//   flam         time (192), velocity (85), absolute (0), before (0)
//   euclidean    steps (16), pulses (5), rotation (0), stepticks (ticks), length (ticks), key (60), velocity (100), gate (1), accent (0)
//   snapscale    root (0), scale (index into notetools::scales())
//   scalelevels  level (0 velocity …), start, end, offset
// Build: CMake target `notetoolsrun` (LYNX_BUILD_TOOLS).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

#include "core/NoteTools.h"
#include "core/PianoRollTools.h"

namespace
{
using namespace lynx;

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

const char* tools[] = { "strum", "arpeggiate", "flip", "randomise", "limit", "humanize", "repeat", "quantize",
                        "chop", "flam", "euclidean", "snapscale", "scalelevels" };

int usage()
{
    std::fprintf (stderr, "usage: notetoolsrun --list | notetoolsrun <fixture.json> <tool> [--set key=value]... <out.json>\n");
    return 2;
}
} // namespace

int main (int argc, char** argv)
{
    std::string fixture, tool, out;
    std::map<std::string, double> set;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--list")
        {
            for (const auto* t : tools)
                std::printf ("%s\n", t);
            return 0;
        }
        if (a == "--set" && i + 1 < argc)
        {
            const std::string kv = argv[++i];
            const auto eq = kv.find ('=');
            if (eq == std::string::npos)
                return usage();
            set[kv.substr (0, eq)] = std::atof (kv.substr (eq + 1).c_str());
        }
        else if (a == "-h" || a == "--help")
            return usage();
        else if (fixture.empty())
            fixture = a;
        else if (tool.empty())
            tool = a;
        else
            out = a;
    }
    if (fixture.empty() || tool.empty() || out.empty())
        return usage();
    std::ifstream f (fixture);
    if (! f)
    {
        std::fprintf (stderr, "notetoolsrun: cannot read %s\n", fixture.c_str());
        return 3;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    const auto text = ss.str();
    const auto notesAt = text.find ("\"notes\"");
    const auto head = notesAt == std::string::npos ? text.size() : notesAt;
    const double fppq = numberAfter (text, 0, head, "ppq", 96.0);
    const double bpm = numberAfter (text, 0, head, "bpm", 120.0);
    const double scale = (double) ppq / fppq;
    auto ticks = [&] (const char* key, double dflt) { return (std::int64_t) std::llround ((set.count (key) ? set[key] : dflt) * scale); };
    auto val = [&] (const char* key, double dflt) { return set.count (key) ? set[key] : dflt; };
    Pattern p;
    if (notesAt != std::string::npos)
    {
        auto pos = text.find ('[', notesAt);
        const auto end = text.find (']', pos);
        while (pos != std::string::npos && pos < end)
        {
            const auto open = text.find ('{', pos);
            if (open == std::string::npos || open > end)
                break;
            const auto close = text.find ('}', open);
            Note n;
            n.start = (std::int64_t) std::llround (numberAfter (text, open, close, "t", 0) * scale);
            n.length = std::max<std::int64_t> (1, (std::int64_t) std::llround (numberAfter (text, open, close, "len", fppq) * scale));
            n.key = (int) numberAfter (text, open, close, "key", 60);
            n.velocity = (float) (numberAfter (text, open, close, "vel", 100) / 128.0);
            n.pan = (float) std::clamp ((numberAfter (text, open, close, "pan", 64) - 64.0) / 64.0, -1.0, 1.0);
            n.channel = (int) numberAfter (text, open, close, "channel", 0);
            p.notes.push_back (n);
            pos = close + 1;
        }
    }
    std::vector<int> all ((std::size_t) p.notes.size());
    std::iota (all.begin(), all.end(), 0);
    const auto in = p.notes.size();
    if (tool == "strum")
    {
        notetools::StrumOptions o;
        o.spread = ticks ("spread", 40.0 / scale);
        o.curve = (float) val ("curve", o.curve);
        o.velocityStep = (float) val ("velstep", o.velocityStep);
        o.downward = val ("downward", 0) != 0;
        o.alternate = val ("alternate", 0) != 0;
        o.keepEnds = val ("keepends", 1) != 0;
        notetools::strum (p, all, o);
    }
    else if (tool == "arpeggiate")
    {
        notetools::ArpeggiateOptions o;
        o.step = ticks ("step", (double) ticksPerStep / scale);
        o.gate = (float) val ("gate", o.gate);
        o.direction = (int) val ("direction", o.direction);
        o.octaves = (int) val ("octaves", o.octaves);
        notetools::arpeggiate (p, all, o);
    }
    else if (tool == "flip")
        notetools::flip (p, all, val ("horizontal", 1) != 0, val ("vertical", 0) != 0, val ("preservestarts", 0) != 0);
    else if (tool == "randomise")
    {
        notetools::RandomiseOptions o;
        o.velocity = (float) val ("velocity", o.velocity);
        o.pan = (float) val ("pan", o.pan);
        o.finePitch = (float) val ("finepitch", o.finePitch);
        o.modX = (float) val ("modx", o.modX);
        o.modY = (float) val ("mody", o.modY);
        o.release = (float) val ("release", o.release);
        o.timing = ticks ("timing", 0.0);
        o.length = (float) val ("length", o.length);
        o.bipolar = val ("bipolar", 1) != 0;
        o.seed = (std::uint32_t) val ("seed", 1);
        notetools::randomise (p, all, o);
    }
    else if (tool == "limit")
    {
        notetools::LimitOptions o;
        o.lowKey = (int) val ("low", o.lowKey);
        o.highKey = (int) val ("high", o.highKey);
        o.minVelocity = (float) (val ("minvel", 0.0) / 128.0);
        o.maxVelocity = (float) (val ("maxvel", 128.0) / 128.0);
        o.root = (int) val ("root", 0);
        o.scale = (int) val ("scale", 0);
        o.snap = (int) val ("snap", 0);
        o.wrap = val ("wrap", 0) != 0;
        o.transpose = (int) val ("transpose", 0);
        notetools::limit (p, all, o);
    }
    else if (tool == "humanize")
    {
        notetools::HumanizeOptions o;
        o.timing = ticks ("timing", 6.0 / scale);
        o.velocity = (float) val ("velocity", o.velocity);
        o.length = (float) val ("length", o.length);
        o.softerOffbeats = val ("softer", 1) != 0;
        o.seed = (std::uint32_t) val ("seed", 1);
        notetools::humanize (p, all, o);
    }
    else if (tool == "repeat")
    {
        notetools::RepeatOptions o;
        o.rate = ticks ("rate", (double) ticksPerStep / scale);
        o.gate = (float) val ("gate", o.gate);
        o.decay = (float) val ("decay", o.decay);
        o.pitchStep = (int) val ("pitchstep", 0);
        notetools::repeatNotes (p, all, o);
    }
    else if (tool == "quantize")
    {
        prtools::QuantizeOptions o;
        o.start = (float) val ("start", o.start);
        o.duration = (float) val ("duration", o.duration);
        o.sensitivity = (int) val ("sensitivity", o.sensitivity);
        o.durationMode = (int) val ("durationmode", o.durationMode);
        prtools::quantize (p, all, prtools::gridScore (ticks ("step", (double) ticksPerStep / scale), (float) val ("swing", 0.0)), o);
    }
    else if (tool == "chop")
    {
        prtools::ChopOptions o;
        o.timeMul = (int) val ("timemul", o.timeMul);
        o.absolute = val ("absolute", 1) != 0;
        o.groupNotes = val ("group", 0) != 0;
        prtools::chop (p, all, prtools::gridScore (ticks ("step", (double) ticksPerStep / scale)), o);
    }
    else if (tool == "flam")
    {
        prtools::FlamOptions o;
        o.time = (int) val ("time", o.time);
        o.velocity = (int) val ("velocity", o.velocity);
        o.absolute = val ("absolute", 0) != 0;
        o.before = val ("before", 0) != 0;
        prtools::flam (p, all, o, bpm);
    }
    else if (tool == "euclidean")
    {
        notetools::EuclideanOptions o;
        o.steps = (int) val ("steps", o.steps);
        o.pulses = (int) val ("pulses", o.pulses);
        o.rotation = (int) val ("rotation", o.rotation);
        o.stepTicks = ticks ("stepticks", (double) ticksPerStep / scale);
        o.length = ticks ("length", (double) o.length / scale);
        o.key = (int) val ("key", o.key);
        o.velocity = (float) (val ("velocity", 100.0) / 128.0);
        o.gate = (float) val ("gate", o.gate);
        o.accent = (float) val ("accent", o.accent);
        notetools::euclidean (p, all, o);
    }
    else if (tool == "snapscale")
        notetools::snapNotesToScale (p, all, (int) val ("root", 0), (int) val ("scale", 1));
    else if (tool == "scalelevels")
        notetools::scaleLevels (p, all, (notetools::Level) (int) val ("level", 0), (float) val ("start", 1.0), (float) val ("end", 1.0),
                                (float) val ("offset", 0.0));
    else
    {
        std::fprintf (stderr, "notetoolsrun: no tool '%s' (notetoolsrun --list)\n", tool.c_str());
        return 2;
    }
    auto notes = p.notes;
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.key < b.key; });
    std::ofstream o (out);
    o << "{\"tool\":\"" << tool << "\",\"ppq\":" << fppq << ",\"bpm\":" << bpm << ",\"notes_in\":" << in << ",\"notes\":[";
    for (std::size_t k = 0; k < notes.size(); ++k)
    {
        const auto& n = notes[k];
        char b[320];
        std::snprintf (b, sizeof (b),
                       "%s{\"t\":%lld,\"len\":%lld,\"key\":%d,\"vel\":%.3f,\"pan\":%.3f,\"channel\":%d,\"t_exact\":%.4f,\"len_exact\":%.4f}", k ? "," : "",
                       (long long) std::llround ((double) n.start / scale), (long long) std::llround ((double) n.length / scale), n.key, n.velocity * 128.0,
                       n.pan * 64.0 + 64.0, n.channel, (double) n.start / scale, (double) n.length / scale);
        o << b;
    }
    o << "]}\n";
    std::printf ("notetoolsrun: %s: %zu -> %zu notes -> %s\n", tool.c_str(), in, notes.size(), out.c_str());
    return 0;
}
