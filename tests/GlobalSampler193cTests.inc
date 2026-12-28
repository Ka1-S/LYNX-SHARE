// Round 193c (issue #589): the Global sampler's memory, a RollingAudioLog in Position::trackOutput: only the chosen track
// is kept (0 the Master), a silent insert's block keeps the time, the other positions' taps don't write, and off it holds
// nothing.

#include "core/GlobalSampler.h"
#include "core/RollingAudioLog.h"

TEST (round193c_global_sampler_keeps_only_its_track)
{
    using namespace lynx;
    RollingAudioLog memory;
    memory.setPosition (RollingAudioLog::Position::trackOutput);
    memory.setTrack (3);
    memory.setLengthSeconds (globalsampler::defaultSeconds);
    memory.setSampleRate (1000.0);
    // off: nothing allocated, nothing kept
    std::vector<float> one (100, 0.5f), two (100, -0.25f);
    memory.pushTrack (3, one.data(), one.data(), 100);
    CHECK (memory.bytesInUse() == 0);
    RollingAudioLog::Dump dump;
    CHECK (! memory.dump (dump));
    memory.setEnabled (true);
    CHECK (memory.bytesInUse() > 0);
    // other tracks, the Master and the logger's own positions write nothing
    memory.pushTrack (2, two.data(), two.data(), 100);
    memory.pushTrack (0, two.data(), two.data(), 100);
    memory.push (RollingAudioLog::Position::postEffects, two.data(), two.data(), 100);
    CHECK (! memory.dump (dump));
    // its own track: kept, then a silent block (an idle insert), then sound again: 300 frames, the zeros in the middle
    memory.pushTrack (3, one.data(), one.data(), 100);
    memory.pushTrackSilence (3, 100);
    memory.pushTrack (3, one.data(), one.data(), 100);
    CHECK (memory.dump (dump));
    CHECK (dump.left.size() == 300 && dump.right.size() == 300 && dump.rate == 1000.0);
    CHECK (dump.left[0] == 0.5f && dump.left[150] == 0.0f && dump.left[299] == 0.5f);
    // the Master: track 0
    memory.setTrack (0);
    memory.pushTrack (3, two.data(), two.data(), 100);
    memory.pushTrack (0, two.data(), two.data(), 100);
    CHECK (memory.dump (dump) && dump.left.size() == 400 && dump.left.back() == -0.25f);
    memory.setEnabled (false);
    CHECK (memory.bytesInUse() == 0 && ! memory.dump (dump));
}
