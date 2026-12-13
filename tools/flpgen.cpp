// flpgen (round 190wi, audit 0.1.35 Wave 0, protocol E.md §3 / §5): the engine audit's synthetic test projects, written
// as FL Studio projects (core/FlpExport, the File › Export › FL Studio path) so FL (`scripts/flref-fl.sh`, FL lock) and
// LYNX (`renderwav`) render the same project. Every case uses FL's Sampler with a WAV written beside the project, so
// both sides play the same source.
//
//   flpgen --list
//   flpgen <case> <out.flp> [--winroot <prefix>=<drive>] [--bpm B]
//     --winroot /mnt/e=E:   how the sample path is written into the project (FL on Windows reads E:\…); default: the
//                           path as it is, with /mnt/<d>/ turned into <D>:\ automatically
// Cases:
//   clicks        a 1-sample click on every beat, 16 beats at 120 BPM (note timing: onsets vs the ideal grid)
//   clicks-swing  16th-note clicks for 4 bars with the song's swing at 50 % (swing law)
//   tempo-ramp    a click per beat, the tempo automated 90 → 180 BPM over 8 bars (tempo map)
//   panlaw        a 1 kHz sine (−20 dBFS) once per second, 21 times, the channel pan automated in steps −100 … +100 %
//   sampler-pitch a 1 kHz sine played at keys C3 … C7 by octaves and ±7 st (resampling: aliasing, ripple)
//   vol-ramp      a 1 kHz sine held 8 s, the channel volume automated 0 → 100 % over 4 s then stepped (automation timing,
//                 zipper)
// Output: <out.flp>, the WAVs beside it (<out stem>-click.wav / -sine.wav), and <out stem>.json (case, bpm, events: the
// ideal onset of every note in seconds and samples at 44.1 / 48 kHz, the automation plan) for scripts/audit/audit-timing.py.
// Build: CMake target `flpgen` (LYNX_BUILD_TOOLS).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "core/FlpExport.h"
#include "core/Song.h"

namespace
{
using namespace lynx;
namespace fs = std::filesystem;
constexpr double pi = 3.14159265358979323846;

void writeWav16 (const std::string& path, const std::vector<float>& x, int rate)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
    const auto bytes = (std::uint32_t) x.size() * 2u;
    f.write ("RIFF", 4);
    u32 (36 + bytes);
    f.write ("WAVEfmt ", 8);
    u32 (16);
    u16 (1);
    u16 (1);
    u32 ((std::uint32_t) rate);
    u32 ((std::uint32_t) rate * 2u);
    u16 (2);
    u16 (16);
    f.write ("data", 4);
    u32 (bytes);
    for (const auto v : x)
    {
        const auto s = (std::int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f);
        f.write ((const char*) &s, 2);
    }
}

std::string windowsPath (std::string p, const std::string& prefix, const std::string& drive)
{
    if (! prefix.empty() && p.rfind (prefix, 0) == 0)
        p = drive + p.substr (prefix.size());
    else if (p.size() > 6 && p.rfind ("/mnt/", 0) == 0 && p[6] == '/')
        p = std::string (1, (char) std::toupper ((unsigned char) p[5])) + ":" + p.substr (6);
    std::replace (p.begin(), p.end(), '/', '\\');
    return p;
}

Note note (double beat, double beats, int key, float velocity = 0.78f)
{
    Note n;
    n.channel = 0;
    n.start = (std::int64_t) std::llround (beat * ppq);
    n.length = std::max<std::int64_t> (1, (std::int64_t) std::llround (beats * ppq));
    n.key = key;
    n.velocity = velocity;
    return n;
}

Automation ramp (AutomationTarget target, const std::vector<std::pair<double, float>>& beatsValues)
{
    Automation a;
    a.target = target;
    for (const auto& [beat, value] : beatsValues)
    {
        AutomationPoint p;
        p.tick = (std::int64_t) std::llround (beat * ppq);
        p.value = value;
        a.points.push_back (p);
    }
    return a;
}
} // namespace

int main (int argc, char** argv)
{
    std::string kase, out, rootPrefix, rootDrive;
    double bpm = 120.0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--list")
        {
            std::printf ("clicks\nclicks-swing\ntempo-ramp\npanlaw\nsampler-pitch\nvol-ramp\n");
            return 0;
        }
        if (a == "--winroot" && i + 1 < argc)
        {
            const std::string v = argv[++i];
            const auto eq = v.find ('=');
            rootPrefix = v.substr (0, eq);
            rootDrive = eq == std::string::npos ? "" : v.substr (eq + 1);
        }
        else if (a == "--bpm" && i + 1 < argc)
            bpm = std::atof (argv[++i]);
        else if (kase.empty())
            kase = a;
        else
            out = a;
    }
    if (kase.empty() || out.empty())
    {
        std::fprintf (stderr, "usage: flpgen --list | flpgen <case> <out.flp> [--winroot /mnt/e=E:] [--bpm B]\n");
        return 2;
    }
    const auto stem = (fs::path (out).parent_path() / fs::path (out).stem()).string();
    const auto absStem = fs::absolute (stem).string();
    // the sources (44.1 kHz, 16-bit mono)
    const int srcRate = 44100;
    std::string sample;
    if (kase.rfind ("clicks", 0) == 0 || kase == "tempo-ramp")
    {
        std::vector<float> click ((std::size_t) (srcRate / 20), 0.0f);
        click[0] = 0.9f;
        sample = absStem + "-click.wav";
        writeWav16 (sample, click, srcRate);
    }
    else
    {
        std::vector<float> sine ((std::size_t) srcRate * 10);
        for (std::size_t i = 0; i < sine.size(); ++i)
            sine[i] = (float) (0.1 * std::sin (2.0 * pi * 1000.0 * (double) i / srcRate)); // -20 dBFS peak
        sample = absStem + "-sine.wav";
        writeWav16 (sample, sine, srcRate);
    }

    Song song;
    song.bpm = bpm;
    song.mixer = Song::defaultMixer (2);
    ChannelDef ch;
    ch.name = "Source";
    ch.instrument = InstrumentKind::sampler;
    ch.samplePath = sample;
    ch.mixerTrack = 1;
    ch.volume = 0.78f;
    song.channels.push_back (ch);
    auto& p = song.patterns.emplace_back();
    p.name = kase;
    double beats = 16.0;
    std::string plan;
    if (kase == "clicks")
        for (int b = 0; b < 16; ++b)
            p.notes.push_back (note (b, 0.25, 60));
    else if (kase == "clicks-swing")
    {
        song.swing = 0.5f;
        for (int s = 0; s < 64; ++s)
            p.notes.push_back (note (s * 0.25, 0.125, 60));
        plan = "\"swing\":0.5";
    }
    else if (kase == "tempo-ramp")
    {
        beats = 32.0;
        for (int b = 0; b < 32; ++b)
            p.notes.push_back (note (b, 0.25, 60));
        AutomationTarget t;
        t.kind = AutomationTargetKind::tempo;
        song.automations.push_back (ramp (t, { { 0.0, valueFromTempo (90.0) }, { 32.0, valueFromTempo (180.0) } }));
        plan = "\"tempo\":{\"from\":90,\"to\":180,\"beats\":32}";
    }
    else if (kase == "panlaw")
    {
        beats = 2.0 * 21.0;
        std::vector<std::pair<double, float>> steps;
        for (int k = 0; k < 21; ++k)
        {
            p.notes.push_back (note (k * 2.0, 1.0, 60));
            const auto pan = -1.0f + 0.1f * (float) k;
            steps.push_back ({ k * 2.0 - 0.5, 0.5f + 0.5f * pan });
            steps.push_back ({ k * 2.0 + 1.5, 0.5f + 0.5f * pan });
        }
        steps.front().first = 0.0;
        AutomationTarget t;
        t.kind = AutomationTargetKind::channelPan;
        song.automations.push_back (ramp (t, steps));
        plan = "\"pan_steps\":21";
    }
    else if (kase == "sampler-pitch")
    {
        int k = 0;
        for (int key : { 48, 60, 72, 84, 96, 53, 67 })
            p.notes.push_back (note (2.0 * k++, 1.5, key));
        beats = 2.0 * k;
        plan = "\"keys\":[48,60,72,84,96,53,67]";
    }
    else if (kase == "vol-ramp")
    {
        beats = 16.0;
        p.notes.push_back (note (0.0, 16.0, 60));
        AutomationTarget t;
        t.kind = AutomationTargetKind::channelVolume;
        song.automations.push_back (ramp (t, { { 0.0, 0.0f }, { 8.0, 1.0f }, { 10.0, 1.0f }, { 10.0, 0.5f }, { 12.0, 0.5f }, { 12.0, 0.25f } }));
        plan = "\"volume\":\"0->1 over 8 beats, steps at 10 and 12 beats\"";
    }
    else
    {
        std::fprintf (stderr, "flpgen: no case '%s' (flpgen --list)\n", kase.c_str());
        return 2;
    }
    Clip clip;
    clip.pattern = 0;
    clip.start = 0;
    clip.length = (std::int64_t) std::llround (beats * ppq);
    song.playlist.push_back (clip);
    for (std::size_t a = 0; a < song.automations.size(); ++a)
    {
        Clip ac;
        ac.kind = ClipKind::automation;
        ac.automation = (int) a;
        ac.track = 1 + (int) a;
        ac.start = 0;
        ac.length = clip.length;
        song.playlist.push_back (ac);
    }
    song.mode = PlayMode::song;

    flpexport::Options options;
    options.samplePath = [&] (const std::string& path) { return windowsPath (path, rootPrefix, rootDrive); };
    options.sampleSeconds = [] (const std::string&) { return 0.0; };
    flpexport::Report report;
    const auto bytes = flpexport::exportFlp (song, options, report);
    if (bytes.empty())
    {
        std::fprintf (stderr, "flpgen: the export wrote nothing\n");
        return 3;
    }
    std::ofstream (out, std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    // the ideal onsets (constant tempo cases; the tempo ramp integrates its law)
    std::ofstream j (stem + ".json");
    j << "{\"case\":\"" << kase << "\",\"bpm\":" << bpm << ",\"flp\":\"" << out << "\",\"sample\":\"" << sample << "\"" << (plan.empty() ? "" : ",") << plan
      << ",\"events\":[";
    for (std::size_t k = 0; k < p.notes.size(); ++k)
    {
        const auto beat = (double) p.notes[k].start / ppq;
        double seconds = 0.0;
        if (kase == "tempo-ramp")
        {
            // tempo linear in beats from 90 to 180 over 32 beats: t = ∫ 60 / bpm(b) db
            const double b0 = 90.0, b1 = 180.0, span = 32.0, slope = (b1 - b0) / span;
            seconds = 60.0 / slope * std::log ((b0 + slope * beat) / b0);
        }
        else
        {
            auto start = p.notes[k].start;
            if (song.swing > 0.0f)
                start += swingDelay (start, song.swing, 1.0f);
            seconds = (double) start / ppq * 60.0 / bpm;
        }
        j << (k ? "," : "") << "{\"beat\":" << beat << ",\"key\":" << p.notes[k].key << ",\"t\":" << seconds << ",\"s44\":" << seconds * 44100.0
          << ",\"s48\":" << seconds * 48000.0 << "}";
    }
    j << "],\"report\":{\"exact\":" << report.exact.size() << ",\"rendered\":" << report.rendered.size() << ",\"dropped\":" << report.dropped.size()
      << ",\"notes\":" << report.notes.size() << "}}\n";
    for (const auto& d : report.dropped)
        std::fprintf (stderr, "flpgen: dropped: %s\n", d.c_str());
    std::printf ("flpgen: %s -> %s (%zu bytes, %zu notes, %zu automations)\n", kase.c_str(), out.c_str(), bytes.size(), p.notes.size(), song.automations.size());
    return 0;
}
