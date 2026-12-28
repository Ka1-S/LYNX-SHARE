#pragma once

// Issue #559 (round 193b): a small colour mark before each line of a linked track header's I/O column (In, Out, Send), so
// what is connected shows without reading. The colours are the routing cables' (theme::routeColours): what comes in is
// blue, what goes out has the accent, nothing connected is grey. Never the colour alone: a connection is a
// filled pill, a sidechain link (a send at level 0) an outlined one in its colour, "none" an outlined grey one, and the text
// stays as it was. LYNX's own (the I/O column is LYNX's too, round 190ss).
//
// No JUCE: tested in tests/Round193bTests.inc.

namespace lynx::iomarks
{
enum class Mark
{
    nothing,  // no input chosen, no route to the Master
    input,    // the audio device's input
    output,   // the route to the Master
    send,     // a send
    sidechain // a send at level 0: the other insert's compressors listen
};
constexpr Mark ofInput (int inputChannel) noexcept { return inputChannel >= 0 ? Mark::input : Mark::nothing; }
constexpr Mark ofOutput (bool toMaster) noexcept { return toMaster ? Mark::output : Mark::nothing; }
constexpr Mark ofSend (float level) noexcept { return level > 0.0f ? Mark::send : Mark::sidechain; }
} // namespace lynx::iomarks
