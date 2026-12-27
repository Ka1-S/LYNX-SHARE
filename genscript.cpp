// genscript <pid> <staged> <target> <project or ""> <log>: the swap script of the released 0.1.35, unchanged, on stdout
#include "MacUpdateSwap.h"
#include <cstdio>
#include <cstdlib>
int main (int, char** v)
{
    lynx::macupdate::SwapPlan p;
    p.pid = (std::uint32_t) std::atoi (v[1]);
    p.staged = v[2]; p.target = v[3]; p.project = v[4]; p.log = v[5];
    std::fputs (lynx::macupdate::swapScript (p).c_str(), stdout);
}
