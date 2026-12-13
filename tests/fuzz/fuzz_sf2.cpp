// libFuzzer: SoundFonts (.sf2 / .sf3) through LYNX Soundfont, round 190yb: the reader, the preset scan, and a short render
// of the parsed font (the regions' sample offsets and loops are used by the voices). See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/SoundFont.h"

#include <array>

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    const auto file = fuzz::bytes (data, size);
    (void) sf::scanFont (file);
    std::string error;
    auto font = sf::parseFont (file, &error);
    if (font == nullptr)
        return 0;
    const auto handle = sf::FontLibrary::adopt (font);
    std::array<float, 256> left {}, right {};
    const auto presets = std::min<std::size_t> (font->presets.size(), 3);
    for (std::size_t p = 0; p < presets; ++p)
    {
        auto instrument = sf::makeInstrument (handle);
        auto channel = sf::makeChannel ({}, font->presets[p].bank, font->presets[p].program);
        channel.modelParams[(std::size_t) sf::pResampling] = (float) (p % 4);
        instrument->prepare (44100.0);
        instrument->configure (channel, 120.0);
        const std::uint8_t wheel[] = { 0xB0, 1, 100 }, bend[] = { 0xE0, 0, 100 }, pressure[] = { 0xD0, 90 };
        instrument->midiMessage (wheel, 3), instrument->midiMessage (bend, 3), instrument->midiMessage (pressure, 2);
        for (const auto& region : font->presets[p].regions)
        {
            instrument->noteOn (region.loKey, (float) region.hiVel / 127.0f);
            if (&region - font->presets[p].regions.data() >= 8)
                break;
        }
        instrument->noteOn (60, 0.8f);
        for (int block = 0; block < 24; ++block)
        {
            if (block == 12)
                instrument->allNotesOff();
            instrument->render (left.data(), right.data(), (int) left.size(), 1.0f, 1.0f);
        }
    }
    return 0;
}
