// Renders a Fruity DX10 state with LYNX's engine exactly like our round-42 reference model drives it (verification
// harness, REA_rodada42): dx10render <state.bin> <out.f32> <length> <rate> [blk=N] [maxpoly=N] [tick=N] [ppq=N] [tempo=X]
//   [note=start,key,initVol,finalVol,finalPan,pitchOffset,release ...]. Writes interleaved stereo float32.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/Dx10.h"

// (integration 5) Dx10.cpp's channel instrument asks core/FlCalls.h whether an export renders (round 190zj's FL calls); this
// tool links Dx10.cpp alone and renders the engine directly, never that instrument: as before, nothing exports
namespace lynx
{
bool renderInProgress() noexcept { return false; }
}

int main (int argc, char** argv)
{
    if (argc < 5)
    {
        std::fprintf (stderr, "usage: dx10render state.bin out.f32 length rate [blk=N] [maxpoly=N] [tick=N] [ppq=N] [tempo=X] [note=s,k,iv,fv,fp,po,off ...]\n");
        return 2;
    }
    std::ifstream in (argv[1], std::ios::binary);
    const std::vector<std::uint8_t> state ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    const int length = std::atoi (argv[3]);
    const double rate = std::atof (argv[4]);
    lynx::dx10::RefOptions opt;
    std::vector<lynx::dx10::RefNote> notes;
    for (int i = 5; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a.rfind ("blk=", 0) == 0)
            opt.block = std::atoi (a.c_str() + 4);
        else if (a.rfind ("maxpoly=", 0) == 0)
            opt.maxPoly = std::atoi (a.c_str() + 8);
        else if (a.rfind ("tick=", 0) == 0)
            opt.tick = std::atoi (a.c_str() + 5);
        else if (a.rfind ("ppq=", 0) == 0)
            opt.ppq = std::atoi (a.c_str() + 4);
        else if (a.rfind ("tempo=", 0) == 0)
            opt.tempo = std::atof (a.c_str() + 6);
        else if (a.rfind ("note=", 0) == 0)
        {
            lynx::dx10::RefNote n;
            if (std::sscanf (a.c_str() + 5, "%d,%d,%lf,%lf,%lf,%lf,%d", &n.start, &n.key, &n.initVol, &n.finalVol, &n.finalPan, &n.pitchOffset,
                             &n.release)
                >= 6)
                notes.push_back (n);
        }
    }
    const auto out = lynx::dx10::renderReference (state, notes, rate, length, opt);
    if (out.empty())
    {
        std::fprintf (stderr, "state not usable\n");
        return 1;
    }
    std::FILE* f = std::fopen (argv[2], "wb");
    if (f == nullptr)
        return 1;
    std::fwrite (out.data(), sizeof (float), out.size(), f);
    std::fclose (f);
    return 0;
}
