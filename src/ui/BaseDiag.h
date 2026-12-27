#pragma once

// Round 191t: LYNX_BASE_DIAG_DIR=<folder> (with LYNX_BASE_DIAG=1): an editor whose base picture is refused (the paint with it
// differs from the paint without it) leaves both paints there as PNGs, and stderr gets where they differ (the box of the
// differing pixels and the largest channel difference). Diagnostics only; nothing is written without the variable.
// differingBox: where two such paints differ (the base checks leave the element there out of the picture).
#include <juce_gui_basics/juce_gui_basics.h>

#include "platform/ThreadInstructions.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace lynx::skin
{
// Round 191t (PluginSkin.cpp): while a base check paints an editor twice (without, then with its base picture), the
// stretched sprites' placed pictures are neither asked for nor made, only used where they exist, so both paints draw each
// sprite the same way (a picture made between them could change a pixel by one level, and the check would refuse)
void freezeStretchPictures (bool frozen);
struct ScopedStretchPicturesFrozen
{
    ScopedStretchPicturesFrozen() { freezeStretchPictures (true); }
    ~ScopedStretchPicturesFrozen() { freezeStretchPictures (false); }
    ScopedStretchPicturesFrozen (const ScopedStretchPicturesFrozen&) = delete;
    ScopedStretchPicturesFrozen& operator= (const ScopedStretchPicturesFrozen&) = delete;
};
} // namespace lynx::skin

namespace lynx::basediag
{
// Round 191t: the cost of the paints since it was made: the thread's retired instructions where Linux counts them
// (the same on every run), else the high-resolution clock's ticks
class PaintCost
{
public:
    long long now() const
    {
        if (const auto v = counter.now(); v >= 0 && start >= 0)
            return v - start;
        return (long long) (juce::Time::getHighResolutionTicks() - ticks);
    }
    bool counts() const { return start >= 0; } // (instructions, not the clock)

private:
    platform::ThreadInstructions counter;
    long long start = counter.now();
    juce::int64 ticks = juce::Time::getHighResolutionTicks();
};

// the box of the pixels that differ between two pictures of one size, from row `firstRow` on (the rows above it are equal)
inline juce::Rectangle<int> differingBox (const juce::Image::BitmapData& a, const juce::Image::BitmapData& b, int firstRow)
{
    juce::Rectangle<int> box;
    for (int y = juce::jmax (0, firstRow); y < a.height; ++y)
    {
        const auto* pa = a.getLinePointer (y);
        const auto* pb = b.getLinePointer (y);
        if (std::memcmp (pa, pb, (std::size_t) (a.width * a.pixelStride)) == 0)
            continue;
        int x0 = 0, x1 = a.width - 1;
        while (x0 < a.width && std::memcmp (pa + x0 * a.pixelStride, pb + x0 * a.pixelStride, (std::size_t) a.pixelStride) == 0)
            ++x0;
        while (x1 > x0 && std::memcmp (pa + x1 * a.pixelStride, pb + x1 * a.pixelStride, (std::size_t) a.pixelStride) == 0)
            --x1;
        const juce::Rectangle<int> row (x0, y, x1 - x0 + 1, 1);
        box = box.isEmpty() ? row : box.getUnion (row);
    }
    return box;
}

inline void dump (const juce::String& name, const juce::Image& without, const juce::Image& with)
{
    static const auto dir = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG_DIR", {});
    if (dir.isEmpty() || ! without.isValid() || ! with.isValid() || without.getBounds() != with.getBounds())
        return;
    const juce::Image::BitmapData a (without, juce::Image::BitmapData::readOnly), b (with, juce::Image::BitmapData::readOnly);
    juce::Rectangle<int> box;
    int maxDelta = 0, count = 0;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x)
        {
            const auto p = a.getPixelColour (x, y), q = b.getPixelColour (x, y);
            const auto d = juce::jmax (std::abs ((int) p.getRed() - (int) q.getRed()), std::abs ((int) p.getGreen() - (int) q.getGreen()),
                                       std::abs ((int) p.getBlue() - (int) q.getBlue()), std::abs ((int) p.getAlpha() - (int) q.getAlpha()));
            if (d == 0)
                continue;
            ++count;
            maxDelta = juce::jmax (maxDelta, d);
            box = box.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : box.getUnion ({ x, y, 1, 1 });
        }
    std::fprintf (stderr, "BASE_DIAG %s: %d pixels differ in %s, max channel delta %d\n", name.toRawUTF8(), count, box.toString().toRawUTF8(), maxDelta);
    const juce::File folder (dir);
    folder.createDirectory();
    for (const auto& [suffix, image] : { std::pair { juce::String ("-without.png"), without }, std::pair { juce::String ("-with.png"), with } })
    {
        const auto file = folder.getChildFile (name + suffix);
        file.deleteFile();
        juce::FileOutputStream out (file);
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, out);
    }
}
} // namespace lynx::basediag
