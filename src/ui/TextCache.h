#pragma once

// Text drawn again and again with the same words, font and box (mixer strip names, dB readouts, clip names): JUCE 8
// shapes the text (HarfBuzz) on every drawText / drawFittedText, which costs ~0.05-0.1 ms a call on Windows. A busy
// Mixer or Playlist draws hundreds of them per frame (REA round 151: a full Mixer repaint took 12-30 ms). These
// helpers keep the laid-out glyphs, keyed by the text, the font and the box size, and only move them into place.
// Message thread only (the UI's paint calls). Same results as Graphics::drawText / drawFittedText.

#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <unordered_map>

#include "ui/PaintAB.h"

namespace lynx::textcache
{
namespace detail
{
// Round 191o: the kept layouts hold fonts. On macOS a font's face leaves JUCE's static list of faces when it is deleted
// (juce_Fonts_mac.mm, CoreTextTypeface::getRegistered), and that list and its mutex are made after these maps, so they are
// gone first when the process ends: a host that had shown a LYNX plugin's editor aborted as it quit ("mutex lock failed").
// So the maps are never destroyed with the process, and what they hold goes when JUCE shuts down (LYNX closing, the last
// plugin instance deleted), while the list is there.
inline void clearWhenJuceShutsDown();

inline std::unordered_map<juce::String, juce::GlyphArrangement>& cache()
{
    static auto& map = *new std::unordered_map<juce::String, juce::GlyphArrangement>();
    return map;
}

// (round 190rd: `make` a template parameter, no std::function: a lambda with its captures made one on the heap at every
// call, cache hit or not — one allocation per text drawn)
template <typename Make>
inline const juce::GlyphArrangement& get (const juce::String& key, const Make& make)
{
    auto& map = cache();
    if (const auto it = map.find (key); it != map.end())
        return it->second;
    if (map.size() > 6000) // a project switch or a long session: start again rather than grow
        map.clear();
    juce::GlyphArrangement glyphs;
    make (glyphs);
    clearWhenJuceShutsDown();
    return map.emplace (key, std::move (glyphs)).first->second;
}

inline juce::String fontKey (const juce::Font& f)
{
    return f.getTypefaceName() + "|" + f.getTypefaceStyle() + "|" + juce::String (f.getHeight(), 3) + "|" + juce::String (f.getHorizontalScale(), 3)
           + (f.isUnderlined() ? "u" : "");
}

// Round 190gr: the cache found by a 64-bit hash of the call instead of a key string built at every drawText (decimal
// floats, the font's names: allocations and locale-aware number formatting on each call). The call is held the way the
// key string held it (box sizes to 2 decimals for drawText, the minimum scale and the font's height and scale to 3), so
// the same calls share an entry as before and draw the same glyphs; an entry is used only when all of it matches.
// LYNX_PAINT_CACHE=0: the key strings, as before.
struct Call
{
    char kind; // 't' drawText, 'f' drawFittedText
    std::int64_t width, height, minScale; // (drawText: hundredths; drawFittedText: whole pixels; minScale: thousandths)
    int flags, lines;
    bool ellipsis;
};

inline std::int64_t hundredths (float v) noexcept { return std::llround ((double) v * 100.0); }
inline std::int64_t thousandths (float v) noexcept { return std::llround ((double) v * 1000.0); }

struct FontId
{
    juce::String name, style;
    std::int64_t height, scale;
    bool underlined;
    static FontId of (const juce::Font& f)
    {
        return { f.getTypefaceName(), f.getTypefaceStyle(), thousandths (f.getHeight()), thousandths (f.getHorizontalScale()), f.isUnderlined() };
    }
};

struct Entry
{
    Call call;
    juce::Font font; // (kept: equal fonts are found by a pointer compare)
    FontId fontId;
    juce::String text;
    juce::GlyphArrangement glyphs;
};

inline std::uint64_t mixHash (std::uint64_t h, std::uint64_t v) noexcept { return (h ^ v) * 1099511628211ull; }

inline bool sameCall (const Call& a, const Call& b) noexcept
{
    return a.kind == b.kind && a.width == b.width && a.height == b.height && a.minScale == b.minScale && a.flags == b.flags && a.lines == b.lines
           && a.ellipsis == b.ellipsis;
}

inline std::unordered_multimap<std::uint64_t, Entry>& hashed()
{
    static auto& map = *new std::unordered_multimap<std::uint64_t, Entry>();
    return map;
}

struct Width
{
    juce::Font font;
    juce::String text;
    float width;
};

inline std::unordered_multimap<std::uint64_t, Width>& widths()
{
    static auto& map = *new std::unordered_multimap<std::uint64_t, Width>();
    return map;
}

template <typename Make>
inline const juce::GlyphArrangement& getHashed (const Call& call, const juce::Font& font, const juce::String& text, const Make& make)
{
    const auto height = thousandths (font.getHeight()), scale = thousandths (font.getHorizontalScale());
    auto h = mixHash (mixHash (mixHash (1469598103934665603ull, (std::uint64_t) (unsigned char) call.kind), (std::uint64_t) call.width), (std::uint64_t) call.height);
    h = mixHash (mixHash (mixHash (mixHash (h, (std::uint64_t) call.minScale), (std::uint64_t) (std::uint32_t) call.flags), (std::uint64_t) (std::uint32_t) call.lines),
                 call.ellipsis ? 1u : 0u);
    h = mixHash (mixHash (mixHash (h, (std::uint64_t) height), (std::uint64_t) scale), font.isUnderlined() ? 1u : 0u);
    h = mixHash (h, (std::uint64_t) text.hashCode64());
    auto& map = hashed();
    for (auto [it, end] = map.equal_range (h); it != end; ++it)
    {
        const auto& e = it->second;
        if (! sameCall (e.call, call) || e.text != text)
            continue;
        if (e.font == font // (the same font object, or equal options)
            || (e.fontId.height == height && e.fontId.scale == scale && e.fontId.underlined == font.isUnderlined()
                && e.fontId.style == font.getTypefaceStyle() && e.fontId.name == font.getTypefaceName()))
            return e.glyphs;
    }
    if (map.size() > 6000) // a project switch or a long session: start again rather than grow
        map.clear();
    Entry entry { call, font, FontId::of (font), text, {} };
    make (entry.glyphs);
    clearWhenJuceShutsDown();
    return map.emplace (h, std::move (entry))->second.glyphs;
}
} // namespace detail

// Graphics::drawText (text, area, justification, ellipsis) with the current font and colour.
inline void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification justification,
                      bool useEllipsesIfTooBig = true)
{
    if (text.isEmpty() || area.getWidth() <= 0.0f || area.getHeight() <= 0.0f || ! g.clipRegionIntersects (area.getSmallestIntegerContainer()))
        return;
    const auto font = g.getCurrentFont();
    const auto make = [&] (juce::GlyphArrangement& arr) {
        // what Graphics::drawText does, in a box at the origin
        arr.addCurtailedLineOfText (font, text, 0.0f, 0.0f, area.getWidth(), useEllipsesIfTooBig);
        arr.justifyGlyphs (0, arr.getNumGlyphs(), 0.0f, 0.0f, area.getWidth(), area.getHeight(), justification);
    };
    if (ui::paintCache())
    {
        detail::getHashed ({ 't', detail::hundredths (area.getWidth()), detail::hundredths (area.getHeight()), 0, justification.getFlags(), 0,
                             useEllipsesIfTooBig }, font, text, make)
            .draw (g, juce::AffineTransform::translation (area.getX(), area.getY()));
        return;
    }
    const auto key = "t" + juce::String (area.getWidth(), 2) + "x" + juce::String (area.getHeight(), 2) + "|" + juce::String (justification.getFlags())
                     + (useEllipsesIfTooBig ? "e|" : "|") + detail::fontKey (font) + "|" + text;
    const auto& glyphs = detail::get (key, make);
    glyphs.draw (g, juce::AffineTransform::translation (area.getX(), area.getY()));
}

inline void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, juce::Justification justification,
                      bool useEllipsesIfTooBig = true)
{
    drawText (g, text, area.toFloat(), justification, useEllipsesIfTooBig);
}

inline void drawText (juce::Graphics& g, const juce::String& text, int x, int y, int w, int h, juce::Justification justification,
                      bool useEllipsesIfTooBig = true)
{
    drawText (g, text, juce::Rectangle<int> { x, y, w, h }, justification, useEllipsesIfTooBig);
}

// Graphics::drawFittedText (text, area, justification, maximumLines, minimumHorizontalScale).
// Issue #379 (round 190ul): the glyphs are never narrowed to fit; a text too long is cut with "…" (more lines: a smaller
// font first). A smaller `minimumHorizontalScale` is taken as 1.
inline void drawFittedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, juce::Justification justification,
                            int maximumLines, float minimumHorizontalScale = 1.0f)
{
    if (text.isEmpty() || area.getWidth() <= 0 || area.getHeight() <= 0 || ! g.clipRegionIntersects (area))
        return;
    minimumHorizontalScale = 1.0f;
    const auto font = g.getCurrentFont();
    const auto make = [&] (juce::GlyphArrangement& arr) {
        arr.addFittedText (font, text, 0.0f, 0.0f, (float) area.getWidth(), (float) area.getHeight(), justification, maximumLines,
                           minimumHorizontalScale);
    };
    if (ui::paintCache())
    {
        detail::getHashed ({ 'f', area.getWidth(), area.getHeight(), detail::thousandths (minimumHorizontalScale), justification.getFlags(), maximumLines,
                             false }, font, text, make)
            .draw (g, juce::AffineTransform::translation ((float) area.getX(), (float) area.getY()));
        return;
    }
    const auto key = "f" + juce::String (area.getWidth()) + "x" + juce::String (area.getHeight()) + "|" + juce::String (justification.getFlags()) + "|"
                     + juce::String (maximumLines) + "|" + juce::String (minimumHorizontalScale, 3) + "|" + detail::fontKey (font) + "|" + text;
    const auto& glyphs = detail::get (key, make);
    glyphs.draw (g, juce::AffineTransform::translation ((float) area.getX(), (float) area.getY()));
}

inline void drawFittedText (juce::Graphics& g, const juce::String& text, int x, int y, int w, int h, juce::Justification justification,
                            int maximumLines, float minimumHorizontalScale = 1.0f)
{
    drawFittedText (g, text, juce::Rectangle<int> { x, y, w, h }, justification, maximumLines, minimumHorizontalScale);
}

// Round 190ki: GlyphArrangement::getStringWidth (font, text) from a cache. JUCE 8 shapes the text on every call (JUCE's
// own arrangement cache covers drawText / drawSingleLineText, not this); the toolbar's tempo and time panels measured
// their readouts several times per paint (round 190jo's fitting loops). The same float as the call, kept per font and
// text. LYNX_PAINT_CACHE=0: measured every time, as before.
inline float stringWidth (const juce::Font& font, const juce::String& text)
{
    if (! ui::paintCache())
        return juce::GlyphArrangement::getStringWidth (font, text);
    auto& map = detail::widths();
    const auto height = detail::thousandths (font.getHeight()), scale = detail::thousandths (font.getHorizontalScale());
    auto h = detail::mixHash (detail::mixHash (detail::mixHash (0x9e3779b97f4a7c15ull, (std::uint64_t) height), (std::uint64_t) scale),
                              (std::uint64_t) text.hashCode64());
    h = detail::mixHash (h, (std::uint64_t) font.getTypefaceStyle().hashCode64());
    for (auto [it, end] = map.equal_range (h); it != end; ++it)
    {
        if (it->second.font == font && it->second.text == text) // (Font's == compares every property)
            return it->second.width;
    }
    if (map.size() > 4000) // (readouts of a long session: start again rather than grow)
        map.clear();
    const auto width = juce::GlyphArrangement::getStringWidth (font, text);
    detail::clearWhenJuceShutsDown();
    map.emplace (h, detail::Width { font, text, width });
    return width;
}

// Round 190zp-a: every kept layout and width forgotten. They are keyed by the font's name and style, not by the face JUCE
// found for them; after Typeface::clearTypefaceCache (another default look, another face behind "<Sans-Serif>") they
// would still give the old face's glyphs and widths.
inline void clearAll()
{
    detail::cache().clear();
    detail::hashed().clear();
    detail::widths().clear();
}

namespace detail
{
struct ClearedAtShutdown final : private juce::DeletedAtShutdown
{
    static bool& waiting()
    {
        static bool w = false;
        return w;
    }
    ClearedAtShutdown() { waiting() = true; }
    ~ClearedAtShutdown() override
    {
        clearAll();
        waiting() = false; // (a host may open LYNX's plugins again: the next kept layout makes a new one)
    }
};

inline void clearWhenJuceShutsDown()
{
    if (! ClearedAtShutdown::waiting())
        new ClearedAtShutdown(); // (JUCE deletes it: DeletedAtShutdown)
}
} // namespace detail
} // namespace lynx::textcache
