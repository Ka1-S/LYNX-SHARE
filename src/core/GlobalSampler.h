#pragma once

// The Global sampler (issue #589, round 193c; the idea of REAPER's "Global Sampler" script, LYNX's own implementation): with
// the LYNX extra on, LYNX keeps the last seconds of the Master, or of one mixer track after its fader, in memory
// (core/RollingAudioLog.h, Position::trackOutput, MeterBank::globalSampler). Tools › Global sampler shows them as one
// strip; any part of it dragged onto the Playlist becomes an audio clip (a WAV in the project's Audio/Recorded folder).
// Off (the default) nothing is kept and the taps cost one relaxed load each.
//
// The choices live here (ui-options.txt "globalSampler", "globalSamplerTrack", "globalSamplerSeconds"); the app sets
// `apply`, which hands them to the engine (its memory is allocated off the audio thread).

#include <atomic>
#include <functional>

namespace lynx::globalsampler
{
inline constexpr int lengths[] = { 30, 60, 120 };
inline constexpr int defaultSeconds = 60;

inline std::atomic<bool>& wanted() noexcept { static std::atomic<bool> on { false }; return on; }
inline std::atomic<int>& track() noexcept { static std::atomic<int> t { 0 }; return t; }   // 0 the Master, n insert n
inline std::atomic<int>& seconds() noexcept { static std::atomic<int> s { defaultSeconds }; return s; }

inline bool validLength (int s) noexcept
{
    for (const auto l : lengths)
        if (l == s)
            return true;
    return false;
}

// set by the app (message thread): hands the choices above to the engine
inline std::function<void()>& apply() { static std::function<void()> f; return f; }
inline void changed()
{
    if (apply())
        apply()();
}
// set by the app: writes ui-options.txt (the window's choices of track and length)
inline std::function<void()>& persist() { static std::function<void()> f; return f; }
} // namespace lynx::globalsampler
