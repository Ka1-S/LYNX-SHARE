// alsrender: imports a Live set (.als) and renders each MIDI track alone, like Live's "All Individual Tracks" export
// (round 190hs: the LYNX side of the Operator / Tetra quality gate). 48 kHz float WAVs, one per track, named
// "<prefix> <track name>.wav", the song from its start for `seconds`.
// Usage: alsrender set.als out-folder [prefix] [seconds] [track-name-filter]
// LYNX_BLOCK=n: block size (default 256). Prints each channel's instrument kind and the render time per track.
// Round 190xx (the 190xs triage's H1 / H2): only the inserts the track's channel reaches run (their own and those its
// sends feed: Live's per-track export hears no other track's effects; before, a self-generating effect such as Platter's
// crackle on any track leaked into every render) and the song's delay compensation is trimmed at the start (before:
// every track started late by the set's total latency, 55 samples in z1, 4096 in k1). LYNX_ALS_OLD=1: as before.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/AlsImport.h"
#include "core/RackRenderer.h"
#include "WavReader.h"

namespace
{
void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int rate)
{
    std::ofstream f (path, std::ios::binary);
    const std::uint32_t frames = (std::uint32_t) l.size(), bytes = frames * 8;
    auto u32 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4), u32 (36 + bytes), f.write ("WAVEfmt ", 8), u32 (16), u16 (3), u16 (2), u32 ((std::uint32_t) rate),
        u32 ((std::uint32_t) rate * 8), u16 (8), u16 (32), f.write ("data", 4), u32 (bytes);
    for (std::uint32_t i = 0; i < frames; ++i)
    {
        f.write ((const char*) &l[i], 4);
        f.write ((const char*) &r[i], 4);
    }
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: alsrender set.als out-folder [prefix] [seconds] [filter]\n");
        return 2;
    }
    std::ifstream in (argv[1], std::ios::binary);
    std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    const std::string out = argv[2], prefix = argc > 3 ? argv[3] : "t";
    const double seconds = argc > 4 ? std::atof (argv[4]) : 12.0;
    const std::string filter = argc > 5 ? argv[5] : "";
    // (round 190wl) absolute Windows paths in the set ("E:/lynx-work/…/sig.wav", as Live saved them) → the WSL mount, as
    // renderwav does; without it every audio track of the captured effect sets imported with its sample missing
    auto toLocal = [] (std::string p) {
        std::replace (p.begin(), p.end(), '\\', '/');
#if ! defined(_WIN32)
        if (p.size() > 2 && p[1] == ':' && p[2] == '/' && std::isalpha ((unsigned char) p[0]))
            p = "/mnt/" + std::string (1, (char) std::tolower ((unsigned char) p[0])) + p.substr (2);
#endif
        return p;
    };
    lynx::AlsImportOptions options;
    lynx::FlpImportReport report;
    options.common.report = &report;
    options.common.fileExists = [&toLocal] (const std::string& p) { return std::filesystem::exists (toLocal (p)); };
    std::string error;
    auto song = lynx::importAls (bytes, options, &error);
    if (! song)
    {
        std::fprintf (stderr, "error: %s\n", error.c_str());
        return 1;
    }
    for (const auto& n : report.unsupported)
        std::printf ("unsupported: %s (%d)\n", n.first.c_str(), n.second);
    // (round 190zj) LYNX_ENGINE_REV=n: every channel's engine revision (ChannelDef::engineRev) set to n after the import (a
    // quality gate renders one set at two revisions with one build: before / after a revision's laws). (round 190zv-A)
    // LYNX_FX_REV=n: every effect slot's engine revision (EffectSlot::engineRev) set to n (an effect law's before / after with
    // one build). (integration 7, round 191b: also inside containers, as renderwav's caps: a Live rack imported as a Patcher
    // keeps its devices as Patcher nodes, so a rack's generators and effects took the default revision and a rack track's
    // render could not be attributed; now the Patcher's nodes (their effects, split-band heads, generator channels and
    // nested Patchers) and a slot's branch chains are set too, in mixer slots and in Patcher channels)
    const char* chRev = std::getenv ("LYNX_ENGINE_REV");
    const char* fxRev = std::getenv ("LYNX_FX_REV");
    if (chRev != nullptr || fxRev != nullptr)
    {
        struct Set
        {
            int fx, ch; // -1: unchanged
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
                if (fx >= 0)
                    s.engineRev = fx;
                for (auto& b : s.branches)
                    for (auto& child : b.chain)
                        slot (child);
                patch (s.patcher);
            }
            void channel (lynx::ChannelDef& c) const
            {
                if (ch >= 0)
                    c.engineRev = ch;
                patch (c.patcher);
            }
        } const set { fxRev != nullptr ? std::atoi (fxRev) : -1, chRev != nullptr ? std::atoi (chRev) : -1 };
        for (auto& ch : song->channels)
            set.channel (ch);
        for (auto& insert : song->mixer)
            for (auto& slot : insert.effects)
                set.slot (slot);
        if (chRev != nullptr)
            std::printf ("engineRev: %d\n", set.ch);
        if (fxRev != nullptr)
            std::printf ("effect engineRev: %d\n", set.fx);
    }
    constexpr int rate = 48000;
    const int block = std::getenv ("LYNX_BLOCK") ? std::max (16, std::atoi (std::getenv ("LYNX_BLOCK"))) : 256;
    const auto total = (std::size_t) (seconds * rate);
    std::filesystem::create_directories (out);
    for (std::size_t c = 0; c < song->channels.size(); ++c)
    {
        auto name = song->channels[c].name;
        // (round 190wl) an audio track's clip channel is named after its sample ("sig.wav" on every track of the captured
        // effect sets): name it after its playlist track, as Live's per-track export does, and render it in a song that
        // holds only that channel and its clips (muting the others rebuilt all 87 tracks' channels for each one)
        const bool audio = song->channels[c].instrument == lynx::InstrumentKind::audioClip;
        if (audio)
            for (const auto& clip : song->playlist)
                if (clip.kind == lynx::ClipKind::audio && clip.channel == (int) c)
                {
                    if (clip.track >= 0 && (std::size_t) clip.track < song->playlistTracks.size() && ! song->playlistTracks[(std::size_t) clip.track].name.empty())
                        name = song->playlistTracks[(std::size_t) clip.track].name;
                    break;
                }
        if (! filter.empty() && name.find (filter) == std::string::npos)
            continue;
        auto solo = *song;
        // (round 190zv-A) the inserts whose effects drive one of this channel's inserts through a link (a side-chained
        // envelope follower: its Peak Controller sits at the end of the source track's insert): their channels play too,
        // their faders at 0 (Live's per-track export hears only this track, the side chain still listens)
        std::vector<int> sideInserts;
        if (! std::getenv ("LYNX_ALS_OLD"))
        {
            const auto own = std::clamp (song->channels[c].mixerTrack, 0, (int) song->mixer.size() - 1);
            for (const auto& a : song->automations)
                if (a.isLive() && a.source.channel < 0 && a.source.track >= 0 && a.source.track != own && a.target.kind == lynx::AutomationTargetKind::effectParam
                    && a.target.index == own)
                    sideInserts.push_back (a.source.track);
        }
        if (audio)
        {
            std::vector<int> keepChannels { (int) c };
            for (std::size_t j = 0; j < song->channels.size(); ++j)
                if (j != c && std::find (sideInserts.begin(), sideInserts.end(), song->channels[j].mixerTrack) != sideInserts.end())
                    keepChannels.push_back ((int) j);
            solo.channels.clear();
            for (const auto j : keepChannels)
                solo.channels.push_back (song->channels[(std::size_t) j]);
            solo.patterns.clear();
            std::vector<lynx::Clip> kept;
            for (const auto& clip : song->playlist)
                if (clip.kind == lynx::ClipKind::audio)
                    if (const auto it = std::find (keepChannels.begin(), keepChannels.end(), clip.channel); it != keepChannels.end())
                    {
                        auto k = clip;
                        k.channel = (int) (it - keepChannels.begin());
                        kept.push_back (k);
                    }
            solo.playlist = kept;
        }
        else
            for (std::size_t j = 0; j < solo.channels.size(); ++j)
                solo.channels[j].muted = j != c;
        const bool old = std::getenv ("LYNX_ALS_OLD") != nullptr;
        if (! old)
        {
            // the inserts this channel reaches: its own, the ones its inserts send to, and Master
            std::vector<bool> reached (solo.mixer.size(), false);
            std::vector<int> todo { std::clamp (song->channels[c].mixerTrack, 0, (int) solo.mixer.size() - 1) }; // (song: round 190wl renders an audio track as a song of its one channel)
            for (const auto t : sideInserts) // (round 190zv-A)
                if (t >= 0 && t < (int) solo.mixer.size())
                {
                    todo.push_back (t);
                    solo.mixer[(std::size_t) t].volume = 0.0f;
                }
            while (! todo.empty())
            {
                const auto t = todo.back();
                todo.pop_back();
                if (t < 0 || t >= (int) solo.mixer.size() || reached[(std::size_t) t])
                    continue;
                reached[(std::size_t) t] = true;
                for (const auto& s : solo.mixer[(std::size_t) t].sends)
                    todo.push_back (s.target);
                if (solo.mixer[(std::size_t) t].toMaster)
                    todo.push_back (0);
            }
            for (std::size_t t = 0; t < solo.mixer.size(); ++t)
                if (! reached[t])
                    solo.mixer[t].effects.clear();
        }
        std::int64_t songTicks = 0;
        solo = lynx::makeExportSong (solo, true, (std::int64_t) std::ceil (lynx::ticksPerSample (solo.bpm, rate) * rate), songTicks);
        lynx::RackState::Factories factories;
        factories.samples = [&toLocal] (const std::string& p) { return lynx::tools::readWav (toLocal (p)); };
        auto state = lynx::RackState::build (solo, nullptr, rate, factories);
        lynx::RackRenderer renderer;
        renderer.prepare (rate, std::max (2048, block));
        const auto trim = old ? (std::size_t) 0 : (std::size_t) std::max (0, state->pdc.total);
        const auto frames = total + trim;
        std::vector<float> l (frames), r (frames);
        const auto tps = lynx::ticksPerSample (solo.bpm, rate);
        double tick = 0.0;
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t pos = 0; pos < frames; pos += (std::size_t) block)
        {
            const auto n = (int) std::min<std::size_t> ((std::size_t) block, frames - pos);
            renderer.process (state.get(), tick < (double) songTicks, tick, n, l.data() + pos, r.data() + pos);
            tick += n * tps;
        }
        const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("%-44s kind %3d  %.1f ms (%.2f %% of real time)\n", name.c_str(), (int) song->channels[c].instrument, ms,
                     100.0 * ms / (seconds * 1000.0));
        l.erase (l.begin(), l.begin() + (std::ptrdiff_t) trim);
        r.erase (r.begin(), r.begin() + (std::ptrdiff_t) trim);
        writeWav (out + "/" + prefix + " " + name + ".wav", l, r, rate);
    }
    return 0;
}
