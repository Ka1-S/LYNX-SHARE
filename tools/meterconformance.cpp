// meterconformance (round 190wi, audit 0.1.35 Wave 0, protocol E.md §5 / D.md §3): LYNX's loudness meter
// (core/Loudness.h: BS.1770-4 / EBU R 128, the meter of the Apex Limiter, the Master loudness readout and Analyse
// sample) against the EBU conformance cases, generated here (no files needed):
//   EBU Tech 3341 (stereo cases):  1–5 integrated loudness, 8 momentary constancy, 9 short-term constancy,
//                                   15–18 true peak (sines near fs/4 … fs/8 with phase offsets, −6 dBFS peak)
//   EBU Tech 3342:                  1–4 loudness range
// The cases follow the documents' signal descriptions (1 kHz sines; "x dBFS" = peak amplitude, so a stereo sine at
// −23 dBFS reads −23.0 LUFS). The multichannel (5.0) and programme-file cases need files and are not built in.
//
//   meterconformance [--rate 48000] [--json out.json]
// Prints one line per case and metric: expected, measured, error, tolerance, pass; the JSON holds the same rows:
//   [{"case","metric","expected","measured","error","unit","tol_low","tol_high","pass"}]. Exit 1 when a case fails.
// Build: CMake target `meterconformance` (LYNX_BUILD_TOOLS).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "core/Loudness.h"

namespace
{
constexpr double pi = 3.14159265358979323846;

struct Segment
{
    double seconds, dbfs, freq = 1000.0, phase = 0.0;
    double fadeS = 0.0; // raised-cosine fade in / out (the true-peak cases: an abrupt start rings in any reconstruction filter)
};

struct Row
{
    std::string id, metric, unit;
    double expected, measured, low, high;
    bool pass() const { return measured - expected >= low - 1e-9 && measured - expected <= high + 1e-9; }
};

// renders the segments (stereo, the same sine on both channels, phase continuous inside a segment) through a meter,
// calling `each` after every 100 ms hop
template <typename F>
void run (lynx::loudness::Meter& m, double sr, const std::vector<Segment>& segs, F&& each)
{
    m.prepare (sr);
    const int hop = (int) std::lround (sr * 0.1);
    std::vector<float> l, r;
    long long t = 0;
    for (const auto& s : segs)
    {
        const auto n = (long long) std::llround (s.seconds * sr);
        const auto a = std::pow (10.0, s.dbfs / 20.0);
        l.resize ((std::size_t) n);
        const auto fade = (long long) std::llround (s.fadeS * sr);
        for (long long i = 0; i < n; ++i)
        {
            auto g = 1.0;
            if (fade > 0 && i < fade)
                g = 0.5 - 0.5 * std::cos (pi * (double) i / (double) fade);
            else if (fade > 0 && i >= n - fade)
                g = 0.5 - 0.5 * std::cos (pi * (double) (n - 1 - i) / (double) fade);
            l[(std::size_t) i] = (float) (g * a * std::sin (2.0 * pi * s.freq * (double) i / sr + s.phase));
        }
        r = l;
        for (long long i = 0; i < n; i += hop)
        {
            const auto k = (int) std::min<long long> (hop, n - i);
            m.process (l.data() + i, r.data() + i, k);
            t += k;
            each ((double) t / sr);
        }
    }
    m.flushTruePeak();
}
} // namespace

int main (int argc, char** argv)
{
    double sr = 48000.0;
    std::string json;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--rate" && i + 1 < argc)
            sr = std::atof (argv[++i]);
        else if (a == "--json" && i + 1 < argc)
            json = argv[++i];
        else
        {
            std::fprintf (stderr, "usage: meterconformance [--rate 48000] [--json out.json]\n");
            return 2;
        }
    }
    std::vector<Row> rows;
    auto integrated = [&] (const std::string& id, const std::vector<Segment>& segs, double expected) {
        lynx::loudness::Meter m;
        run (m, sr, segs, [] (double) {});
        rows.push_back ({ id, "integrated", "LUFS", expected, m.integratedLoudness(), -0.1, 0.1 });
    };
    integrated ("3341-1", { { 20.0, -23.0 } }, -23.0);
    integrated ("3341-2", { { 20.0, -33.0 } }, -33.0);
    integrated ("3341-3", { { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 } }, -23.0);
    integrated ("3341-4", { { 10.0, -72.0 }, { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 }, { 10.0, -72.0 } }, -23.0);
    integrated ("3341-5", { { 20.0, -26.0 }, { 20.1, -20.0 }, { 20.0, -26.0 } }, -23.0);
    // momentary / short-term constancy: the worst deviation from -23 once the window is full
    auto constancy = [&] (const std::string& id, const char* metric, double hiDb, double hiS, double loDb, double loS, int repeats, double windowS, bool momentary) {
        std::vector<Segment> segs;
        for (int k = 0; k < repeats; ++k)
        {
            segs.push_back ({ hiS, hiDb });
            segs.push_back ({ loS, loDb });
        }
        lynx::loudness::Meter m;
        double worst = 0.0;
        run (m, sr, segs, [&] (double t) {
            if (t < windowS + 1e-9)
                return;
            const auto v = momentary ? m.momentary() : m.shortTermLoudness();
            if (std::fabs (v + 23.0) > std::fabs (worst + 23.0) || worst == 0.0)
                worst = v;
        });
        rows.push_back ({ id, metric, "LUFS", -23.0, worst, -0.1, 0.1 });
    };
    constancy ("3341-8", "momentary (worst over the run)", -20.0, 0.18, -30.0, 0.22, 25, 0.4, true);
    constancy ("3341-9", "short-term (worst over the run)", -20.0, 1.34, -30.0, 1.66, 5, 3.0, false);
    // loudness range (EBU Tech 3342)
    auto range = [&] (const std::string& id, const std::vector<double>& levels, double expected) {
        std::vector<Segment> segs;
        for (const auto v : levels)
            segs.push_back ({ 20.0, v });
        lynx::loudness::Meter m;
        run (m, sr, segs, [] (double) {});
        rows.push_back ({ id, "LRA", "LU", expected, m.loudnessRange(), -1.0, 1.0 });
    };
    range ("3342-1", { -20.0, -30.0 }, 10.0);
    range ("3342-2", { -20.0, -15.0 }, 5.0);
    range ("3342-3", { -40.0, -20.0 }, 20.0);
    range ("3342-4", { -50.0, -35.0, -20.0, -35.0, -50.0 }, 15.0);
    // true peak: a -6 dBFS-peak sine whose samples miss the peak (tolerance +0.2 / -0.4 dB, EBU Tech 3341 §2.10)
    auto truePeak = [&] (const std::string& id, double freq, double phaseDeg) {
        lynx::loudness::Meter m;
        run (m, sr, { { 1.0, -6.0, freq, phaseDeg * pi / 180.0, 0.05 } }, [] (double) {});
        rows.push_back ({ id, "true peak", "dBTP", -6.0, m.truePeakDb(), -0.4, 0.2 });
        rows.push_back ({ id, "sample peak (information)", "dBFS", -6.0, m.samplePeakDb(), -99.0, 99.0 });
    };
    truePeak ("3341-15", sr / 4.0, 0.0);
    truePeak ("3341-16", sr / 4.0, 45.0);
    truePeak ("3341-17", sr / 6.0, 60.0);
    truePeak ("3341-18", sr / 8.0, 67.5);

    int failed = 0;
    std::printf ("%-9s %-32s %9s %9s %8s  %s\n", "case", "metric", "expected", "measured", "error", "result");
    for (const auto& r : rows)
    {
        failed += r.pass() ? 0 : 1;
        std::printf ("%-9s %-32s %9.2f %9.3f %+8.3f  %s (%s, tolerance %+.1f/%+.1f)\n", r.id.c_str(), r.metric.c_str(), r.expected, r.measured,
                     r.measured - r.expected, r.pass() ? "pass" : "FAIL", r.unit.c_str(), r.low, r.high);
    }
    if (! json.empty())
    {
        std::ofstream j (json);
        j << "[";
        for (std::size_t k = 0; k < rows.size(); ++k)
        {
            const auto& r = rows[k];
            char b[512];
            std::snprintf (b, sizeof (b),
                           "%s{\"case\":\"%s\",\"metric\":\"%s\",\"expected\":%.4f,\"measured\":%.4f,\"error\":%.4f,\"unit\":\"%s\",\"tol_low\":%.2f,"
                           "\"tol_high\":%.2f,\"pass\":%s,\"rate\":%.0f}",
                           k ? "," : "", r.id.c_str(), r.metric.c_str(), r.expected, r.measured, r.measured - r.expected, r.unit.c_str(), r.low, r.high,
                           r.pass() ? "true" : "false", sr);
            j << b;
        }
        j << "]\n";
    }
    std::printf ("meterconformance: %zu rows, %d failed (%.0f Hz)\n", rows.size(), failed, sr);
    return failed ? 1 : 0;
}
