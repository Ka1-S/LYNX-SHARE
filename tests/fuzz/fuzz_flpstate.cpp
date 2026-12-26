// libFuzzer: the saved state (event 0xD5) of every FL plug-in LYNX reads, round 190yb. See FuzzCommon.h.
// Input: one byte (the channel type), the plug-in's internal name, a 0 byte, the state. The name picks the reader the
// way an .flp does: the state goes to a channel (a generator) and to a mixer slot (an effect) with that name.
#include "FuzzState.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size) { return lynx::fuzz::readState (data, size); }
