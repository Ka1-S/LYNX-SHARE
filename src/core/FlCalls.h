// LYNX SHARE: FL's generator calls while the song plays, shared by the native generators that follow them.
//
// Round 190y8 (Sawer revision 13) found, with Frida on FL's /R render, that FL calls a native generator once per tick of
// the project's PPQ while the song plays: at PPQ 96, 120 bpm and 44.1 kHz calls of 229 / 230 samples, call k from sample
// rint (k · 60 · rate / (PPQ · bpm)) with ties to even (600 / 600 calls; the same project at PPQ 960: 22 / 23 samples).
// A generator whose state moves per call (control chunks, ramps, LFO steps that start again at each call) only plays
// FL's samples when it is called the same way, whatever LYNX's host blocks are. Round 190yg moved the clock out of
// Sawer.cpp so SimSynth (revision 14; FL's Gen_Render runs 48 times between notes a half beat apart, the y3 Frida log)
// renders the same calls.
//
// The owner renders whole calls ahead while the song plays; the host's blocks read them out. A call that fits inside the
// block renders straight into it. A note, a parameter or a slide inside a call takes effect at the next call, as in FL.
// A jump, a tempo change or a PPQ change starts a short call up to the next tick. Stopped (live playing): the host's
// blocks, after the rest of a call rendered ahead.
#pragma once

#include "core/BandFormat.h"

#include <algorithm>
#include <cmath>

namespace lynx
{
class FlCalls
{
public:
    static constexpr int callMax = 8192; // (a longer call, below ~22 bpm at 44.1 kHz and PPQ 96, is cut into pieces)

    // the sample a position falls on, as FL's sequencer places it (core/Scheduler.cpp flSampleOf: ties to even)
    static long long flSample (double samples) noexcept
    {
        const auto below = std::floor (samples);
        if (std::abs (samples - below - 0.5) < 1.0e-6)
            return (long long) (std::fmod (below, 2.0) == 0.0 ? below : below + 1.0);
        return (long long) std::nearbyint (samples);
    }

    void setSongPlaying (bool playing, int ppqOfSong) noexcept { songPlaying = playing, songPpq = std::clamp (ppqOfSong, 1, 960); }
    void setSongTempo (double bpm) noexcept { songBpm = bpm; }
    void setSongPosition (double ticks) noexcept { songTicks = ticks, newBlock = true; }
    bool playing() const noexcept { return songPlaying; }
    // nothing rendered ahead is left to read out
    bool drained() const noexcept { return callPos == callLen; }

    // while the song plays: renders FL's calls with piece (float* l, float* r, int n), which adds n samples into l / r
    template <typename Piece>
    void render (float* left, float* right, int n, double rate, double fallbackBpm, Piece&& piece) noexcept
    {
        const auto bpm = songBpm > 0.0 ? songBpm : fallbackBpm;
        const auto spc = 60.0 * rate / ((double) songPpq * bpm); // samples per call
        if (newBlock || songSample < 0) // (the block's first piece: where the song is; a jump or a tempo change starts a call there)
        {
            newBlock = false;
            const auto at = flSample (songTicks * 60.0 * rate / ((double) ppq * bpm)); // (LYNX's ticks)
            if (at != songSample || bpm != callBpm || songPpq != callPpq) // (the first call then runs up to the next tick)
                callPos = callLen = 0, songSample = at;
            callBpm = bpm, callPpq = songPpq;
        }
        for (int done = 0; done < n;)
        {
            if (callPos == callLen)
            {
                const auto s = songSample;
                auto k = std::floor (((double) s + 0.5) / spc);
                if (flSample ((k + 1.0) * spc) <= s)
                    k += 1.0;
                if (flSample (k * spc) > s)
                    k -= 1.0;
                const auto end = std::max (flSample ((k + 1.0) * spc), s + 1);
                const auto len = (int) std::min<long long> (end - s, callMax);
                if (len <= n - done) // (a call inside the block: straight into it, the same sums)
                {
                    piece (left + done, right + done, len);
                    done += len, songSample += len;
                    continue;
                }
                callLen = len;
                callPos = 0;
                std::fill (callL, callL + callLen, 0.0f);
                std::fill (callR, callR + callLen, 0.0f);
                piece (callL, callR, callLen);
            }
            const auto m = take (left + done, right + done, n - done);
            done += m, songSample += m;
        }
    }

    // stopped: adds the rest of a call rendered ahead (the song has just stopped) and returns how many samples it took;
    // the caller renders the rest of the block itself
    int stopped (float* left, float* right, int n) noexcept
    {
        const auto rest = take (left, right, n);
        songSample = -1;
        return rest;
    }

private:
    // takes up to n samples of the call rendered ahead; returns how many
    int take (float* left, float* right, int n) noexcept
    {
        const auto m = std::min (n, callLen - callPos);
        for (int i = 0; i < m; ++i)
            left[i] += callL[callPos + i], right[i] += callR[callPos + i];
        callPos += m;
        return m;
    }

    bool songPlaying = false, newBlock = false;
    int songPpq = 96, callPpq = 96;
    double songTicks = 0.0, songBpm = 0.0, callBpm = 0.0;
    long long songSample = -1; // (the song's sample the calls have reached; -1: not playing)
    int callPos = 0, callLen = 0;
    float callL[callMax] {}, callR[callMax] {};
};
} // namespace lynx
